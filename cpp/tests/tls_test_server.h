// The server side of TLS for the pretend phone in tests, with Schannel and a self-signed certificate made at start
// (a CryptoAPI key container "TumonPhoneTest" in the current user's profile). Blocking sockets.
#pragma once

#include <winsock2.h>
#include <windows.h>

#define SECURITY_WIN32
#include <wincrypt.h>
#include <security.h>
#include <schannel.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace tumon_test {

class TlsTestCertificate {
public:
    bool Create() {
        const wchar_t* container = L"TumonPhoneTest";
        if (!CryptAcquireContextW(&provider_, container, MS_ENH_RSA_AES_PROV_W, PROV_RSA_AES, 0) &&
            !CryptAcquireContextW(&provider_, container, MS_ENH_RSA_AES_PROV_W, PROV_RSA_AES, CRYPT_NEWKEYSET)) {
            return false;
        }
        HCRYPTKEY key = 0;
        if (!CryptGetUserKey(provider_, AT_KEYEXCHANGE, &key) &&
            !CryptGenKey(provider_, AT_KEYEXCHANGE, (2048u << 16) | CRYPT_EXPORTABLE, &key)) {
            return false;
        }
        CryptDestroyKey(key);
        BYTE name[256];
        DWORD nameSize = sizeof(name);
        if (!CertStrToNameW(X509_ASN_ENCODING, L"CN=Tumon test phone", CERT_X500_NAME_STR, nullptr, name, &nameSize, nullptr)) {
            return false;
        }
        CERT_NAME_BLOB subject{nameSize, name};
        CRYPT_KEY_PROV_INFO info{};
        info.pwszContainerName = const_cast<wchar_t*>(container);
        info.pwszProvName = const_cast<wchar_t*>(MS_ENH_RSA_AES_PROV_W);
        info.dwProvType = PROV_RSA_AES;
        info.dwKeySpec = AT_KEYEXCHANGE;
        CRYPT_ALGORITHM_IDENTIFIER algorithm{};
        algorithm.pszObjId = const_cast<char*>(szOID_RSA_SHA256RSA);
        certificate_ = CertCreateSelfSignCertificate(provider_, &subject, 0, &info, &algorithm, nullptr, nullptr, nullptr);
        if (!certificate_) return false;
        SCHANNEL_CRED settings{};
        settings.dwVersion = SCHANNEL_CRED_VERSION;
        settings.cCreds = 1;
        settings.paCred = &certificate_;
        settings.grbitEnabledProtocols = SP_PROT_TLS1_2_SERVER;
        TimeStamp expiry{};
        if (AcquireCredentialsHandleW(nullptr, const_cast<wchar_t*>(UNISP_NAME_W), SECPKG_CRED_INBOUND, nullptr, &settings,
                                      nullptr, nullptr, &credentials_, &expiry) != SEC_E_OK) {
            return false;
        }
        haveCredentials_ = true;
        return true;
    }
    ~TlsTestCertificate() {
        if (haveCredentials_) FreeCredentialsHandle(&credentials_);
        if (certificate_) CertFreeCertificateContext(certificate_);
        if (provider_) CryptReleaseContext(provider_, 0);
    }
    CredHandle* Credentials() { return &credentials_; }

private:
    HCRYPTPROV provider_ = 0;
    PCCERT_CONTEXT certificate_ = nullptr;
    CredHandle credentials_{};
    bool haveCredentials_ = false;
};

// One accepted connection.
class TlsTestSession {
public:
    TlsTestSession(SOCKET s, CredHandle* credentials) : socket_(s), credentials_(credentials) {}
    ~TlsTestSession() {
        if (haveContext_) DeleteSecurityContext(&context_);
    }

    bool Handshake() {
        std::vector<uint8_t> buffer(32 * 1024);
        for (;;) {
            const int n = recv(socket_, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0);
            if (n <= 0) return false;
            incoming_.insert(incoming_.end(), buffer.data(), buffer.data() + n);
            for (;;) {
                SecBuffer in[2] = {};
                in[0] = {static_cast<unsigned long>(incoming_.size()), SECBUFFER_TOKEN, incoming_.data()};
                in[1].BufferType = SECBUFFER_EMPTY;
                SecBufferDesc inDesc{SECBUFFER_VERSION, 2, in};
                SecBuffer out[1] = {};
                out[0].BufferType = SECBUFFER_TOKEN;
                SecBufferDesc outDesc{SECBUFFER_VERSION, 1, out};
                ULONG attributes = 0;
                const SECURITY_STATUS status = AcceptSecurityContext(
                    credentials_, haveContext_ ? &context_ : nullptr, &inDesc,
                    ASC_REQ_SEQUENCE_DETECT | ASC_REQ_REPLAY_DETECT | ASC_REQ_CONFIDENTIALITY | ASC_REQ_EXTENDED_ERROR |
                        ASC_REQ_ALLOCATE_MEMORY | ASC_REQ_STREAM,
                    0, haveContext_ ? nullptr : &context_, &outDesc, &attributes, nullptr);
                if (status == SEC_E_INCOMPLETE_MESSAGE) break;  // read more
                if (!haveContext_ && (status == SEC_E_OK || status == SEC_I_CONTINUE_NEEDED)) haveContext_ = true;
                if (out[0].pvBuffer) {
                    const bool sent = SendRaw(static_cast<uint8_t*>(out[0].pvBuffer), out[0].cbBuffer);
                    FreeContextBuffer(out[0].pvBuffer);
                    if (!sent) return false;
                }
                if (status != SEC_E_OK && status != SEC_I_CONTINUE_NEEDED) return false;
                if (in[1].BufferType == SECBUFFER_EXTRA && in[1].cbBuffer > 0) {
                    incoming_.erase(incoming_.begin(), incoming_.end() - in[1].cbBuffer);
                } else {
                    incoming_.clear();
                }
                if (status == SEC_E_OK) {
                    return QueryContextAttributesW(&context_, SECPKG_ATTR_STREAM_SIZES, &sizes_) == SEC_E_OK;
                }
                if (incoming_.empty()) break;
            }
        }
    }

    // Reads exactly `size` decrypted bytes.
    bool Read(uint8_t* out, size_t size) {
        std::vector<uint8_t> buffer(32 * 1024);
        while (plain_.size() < size) {
            if (!incoming_.empty() && Decrypt()) continue;
            const int n = recv(socket_, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0);
            if (n <= 0) return false;
            incoming_.insert(incoming_.end(), buffer.data(), buffer.data() + n);
            if (!Decrypt() && plain_.size() < size && incoming_.empty()) return false;
        }
        memcpy(out, plain_.data(), size);
        plain_.erase(plain_.begin(), plain_.begin() + static_cast<std::ptrdiff_t>(size));
        return true;
    }

    bool Write(const std::vector<uint8_t>& data) {
        size_t done = 0;
        while (done < data.size()) {
            const size_t part = std::min<size_t>(data.size() - done, sizes_.cbMaximumMessage);
            std::vector<uint8_t> message(sizes_.cbHeader + part + sizes_.cbTrailer);
            memcpy(message.data() + sizes_.cbHeader, data.data() + done, part);
            SecBuffer b[4] = {};
            b[0] = {sizes_.cbHeader, SECBUFFER_STREAM_HEADER, message.data()};
            b[1] = {static_cast<unsigned long>(part), SECBUFFER_DATA, message.data() + sizes_.cbHeader};
            b[2] = {sizes_.cbTrailer, SECBUFFER_STREAM_TRAILER, message.data() + sizes_.cbHeader + part};
            b[3].BufferType = SECBUFFER_EMPTY;
            SecBufferDesc desc{SECBUFFER_VERSION, 4, b};
            if (EncryptMessage(&context_, 0, &desc, 0) != SEC_E_OK) return false;
            if (!SendRaw(message.data(), b[0].cbBuffer + b[1].cbBuffer + b[2].cbBuffer)) return false;
            done += part;
        }
        return true;
    }

private:
    // Decrypts one record from incoming_ into plain_. False if a whole record is not there yet.
    bool Decrypt() {
        SecBuffer b[4] = {};
        b[0] = {static_cast<unsigned long>(incoming_.size()), SECBUFFER_DATA, incoming_.data()};
        b[1].BufferType = b[2].BufferType = b[3].BufferType = SECBUFFER_EMPTY;
        SecBufferDesc desc{SECBUFFER_VERSION, 4, b};
        if (DecryptMessage(&context_, &desc, 0, nullptr) != SEC_E_OK) return false;
        size_t extra = 0;
        for (const SecBuffer& x : b) {
            if (x.BufferType == SECBUFFER_DATA) {
                const auto* p = static_cast<const uint8_t*>(x.pvBuffer);
                plain_.insert(plain_.end(), p, p + x.cbBuffer);
            }
            if (x.BufferType == SECBUFFER_EXTRA) extra = x.cbBuffer;
        }
        if (extra) incoming_.erase(incoming_.begin(), incoming_.end() - static_cast<std::ptrdiff_t>(extra));
        else incoming_.clear();
        return true;
    }

    bool SendRaw(const uint8_t* data, size_t size) {
        size_t sent = 0;
        while (sent < size) {
            const int n = send(socket_, reinterpret_cast<const char*>(data + sent), static_cast<int>(size - sent), 0);
            if (n <= 0) return false;
            sent += static_cast<size_t>(n);
        }
        return true;
    }

    SOCKET socket_;
    CredHandle* credentials_;
    CtxtHandle context_{};
    bool haveContext_ = false;
    SecPkgContext_StreamSizes sizes_{};
    std::vector<uint8_t> incoming_, plain_;
};

}  // namespace tumon_test
