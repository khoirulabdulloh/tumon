#include "tls_client.h"

#define SECURITY_WIN32
// The order matters: schannel.h needs wincrypt.h, and security.h needs SECURITY_WIN32.
#include <wincrypt.h>
#include <security.h>
#include <schannel.h>
#include <bcrypt.h>

#include <cstring>

namespace tumon {

namespace {

constexpr DWORD kRequest = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY |
                           ISC_REQ_EXTENDED_ERROR | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM |
                           ISC_REQ_MANUAL_CRED_VALIDATION;

void Append(std::vector<uint8_t>* out, const SecBuffer& buffer) {
    if (buffer.pvBuffer && buffer.cbBuffer) {
        const auto* p = static_cast<const uint8_t*>(buffer.pvBuffer);
        out->insert(out->end(), p, p + buffer.cbBuffer);
    }
}

}  // namespace

struct TlsClient::State {
    CredHandle credentials{};
    CtxtHandle context{};
    bool haveCredentials = false;
    bool haveContext = false;
    bool ready = false;
    SecPkgContext_StreamSizes sizes{};
    std::vector<uint8_t> incoming;  // received bytes not used yet

    ~State() {
        if (haveContext) DeleteSecurityContext(&context);
        if (haveCredentials) FreeCredentialsHandle(&credentials);
    }

    // One call of InitializeSecurityContext with what has arrived so far.
    HRESULT Round(std::vector<uint8_t>* out, bool* done);
};

TlsClient::TlsClient() : state_(std::make_unique<State>()) {}
TlsClient::~TlsClient() = default;

HRESULT TlsClient::Start(std::vector<uint8_t>* out) {
    SCHANNEL_CRED settings{};
    settings.dwVersion = SCHANNEL_CRED_VERSION;
    settings.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT;
    // The phone's certificate is self-signed: it is checked by its fingerprint (see the header), not by Windows.
    settings.dwFlags = SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS | SCH_USE_STRONG_CRYPTO;
    TimeStamp expiry{};
    SECURITY_STATUS status = AcquireCredentialsHandleW(nullptr, const_cast<wchar_t*>(UNISP_NAME_W), SECPKG_CRED_OUTBOUND,
                                                       nullptr, &settings, nullptr, nullptr, &state_->credentials, &expiry);
    if (status != SEC_E_OK) return status;
    state_->haveCredentials = true;
    bool done = false;
    return state_->Round(out, &done);
}

HRESULT TlsClient::State::Round(std::vector<uint8_t>* out, bool* done) {
    SecBuffer inBuffers[2] = {};
    inBuffers[0].BufferType = SECBUFFER_TOKEN;
    inBuffers[0].pvBuffer = incoming.empty() ? nullptr : incoming.data();
    inBuffers[0].cbBuffer = static_cast<unsigned long>(incoming.size());
    inBuffers[1].BufferType = SECBUFFER_EMPTY;
    SecBufferDesc in{SECBUFFER_VERSION, 2, inBuffers};
    SecBuffer outBuffers[1] = {};
    outBuffers[0].BufferType = SECBUFFER_TOKEN;
    SecBufferDesc outDesc{SECBUFFER_VERSION, 1, outBuffers};
    DWORD flags = 0;
    TimeStamp expiry{};
    const SECURITY_STATUS status = InitializeSecurityContextW(
        &credentials, haveContext ? &context : nullptr, nullptr, kRequest, 0, 0, haveContext ? &in : nullptr, 0,
        haveContext ? nullptr : &context, &outDesc, &flags, &expiry);
    if (!haveContext && (status == SEC_E_OK || status == SEC_I_CONTINUE_NEEDED)) haveContext = true;
    if (outBuffers[0].pvBuffer) {
        Append(out, outBuffers[0]);
        FreeContextBuffer(outBuffers[0].pvBuffer);
    }
    if (status == SEC_E_INCOMPLETE_MESSAGE) return S_FALSE;  // keep `incoming`, wait for more
    if (status != SEC_E_OK && status != SEC_I_CONTINUE_NEEDED) return status;
    // What the server sent beyond this handshake message is kept for the next round.
    if (haveContext && inBuffers[1].BufferType == SECBUFFER_EXTRA && inBuffers[1].cbBuffer > 0 &&
        inBuffers[1].cbBuffer <= incoming.size()) {
        incoming.erase(incoming.begin(), incoming.end() - inBuffers[1].cbBuffer);
    } else if (haveContext && !incoming.empty()) {
        incoming.clear();
    }
    if (status == SEC_E_OK) {
        *done = true;
        ready = true;
        const SECURITY_STATUS sized = QueryContextAttributesW(&context, SECPKG_ATTR_STREAM_SIZES, &sizes);
        if (sized != SEC_E_OK) return sized;
    }
    return S_OK;
}

HRESULT TlsClient::Step(const uint8_t* data, size_t size, std::vector<uint8_t>* out, bool* done) {
    *done = false;
    if (!state_->haveContext) return E_UNEXPECTED;
    state_->incoming.insert(state_->incoming.end(), data, data + size);
    // One read can hold several handshake messages.
    for (;;) {
        const size_t before = state_->incoming.size();
        const HRESULT hr = state_->Round(out, done);
        if (hr != S_OK || *done) {
            if (*done) {
                PCCERT_CONTEXT certificate = nullptr;
                if (QueryContextAttributesW(&state_->context, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &certificate) != SEC_E_OK ||
                    !certificate) {
                    return SEC_E_CERT_UNKNOWN;
                }
                fingerprint_.assign(32, 0);
                const NTSTATUS hashed = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, certificate->pbCertEncoded,
                                                   certificate->cbCertEncoded, fingerprint_.data(), 32);
                CertFreeCertificateContext(certificate);
                if (hashed < 0) {
                    fingerprint_.clear();
                    return E_FAIL;
                }
            }
            return hr;
        }
        if (state_->incoming.empty() || state_->incoming.size() == before) return S_FALSE;
    }
}

HRESULT TlsClient::Encrypt(const uint8_t* data, size_t size, std::vector<uint8_t>* out) {
    out->clear();
    if (!state_->ready) return E_UNEXPECTED;
    const SecPkgContext_StreamSizes& s = state_->sizes;
    while (size > 0) {
        const size_t part = size < s.cbMaximumMessage ? size : s.cbMaximumMessage;
        std::vector<uint8_t> message(s.cbHeader + part + s.cbTrailer);
        memcpy(message.data() + s.cbHeader, data, part);
        SecBuffer buffers[4] = {};
        buffers[0] = {s.cbHeader, SECBUFFER_STREAM_HEADER, message.data()};
        buffers[1] = {static_cast<unsigned long>(part), SECBUFFER_DATA, message.data() + s.cbHeader};
        buffers[2] = {s.cbTrailer, SECBUFFER_STREAM_TRAILER, message.data() + s.cbHeader + part};
        buffers[3] = {0, SECBUFFER_EMPTY, nullptr};
        SecBufferDesc desc{SECBUFFER_VERSION, 4, buffers};
        const SECURITY_STATUS status = EncryptMessage(&state_->context, 0, &desc, 0);
        if (status != SEC_E_OK) return status;
        const size_t total = buffers[0].cbBuffer + buffers[1].cbBuffer + buffers[2].cbBuffer;
        out->insert(out->end(), message.data(), message.data() + total);
        data += part;
        size -= part;
    }
    return S_OK;
}

HRESULT TlsClient::Decrypt(const uint8_t* data, size_t size, std::vector<uint8_t>* plain) {
    if (!state_->ready) return E_UNEXPECTED;
    std::vector<uint8_t>& incoming = state_->incoming;
    incoming.insert(incoming.end(), data, data + size);
    while (!incoming.empty()) {
        SecBuffer buffers[4] = {};
        buffers[0] = {static_cast<unsigned long>(incoming.size()), SECBUFFER_DATA, incoming.data()};
        buffers[1].BufferType = SECBUFFER_EMPTY;
        buffers[2].BufferType = SECBUFFER_EMPTY;
        buffers[3].BufferType = SECBUFFER_EMPTY;
        SecBufferDesc desc{SECBUFFER_VERSION, 4, buffers};
        const SECURITY_STATUS status = DecryptMessage(&state_->context, &desc, 0, nullptr);
        if (status == SEC_E_INCOMPLETE_MESSAGE) return S_OK;  // wait for the rest of the record
        if (status == SEC_I_CONTEXT_EXPIRED) return S_FALSE;  // the server closed the connection
        if (status != SEC_E_OK) return status;              // includes renegotiation, which the phone never asks
        size_t extra = 0;
        for (const SecBuffer& b : buffers) {
            if (b.BufferType == SECBUFFER_DATA) Append(plain, b);
            if (b.BufferType == SECBUFFER_EXTRA) extra = b.cbBuffer;
        }
        // The data was decrypted in place; keep only the bytes of the next record.
        if (extra > 0 && extra <= incoming.size()) {
            incoming.erase(incoming.begin(), incoming.end() - static_cast<std::ptrdiff_t>(extra));
        } else {
            incoming.clear();
        }
    }
    return S_OK;
}

}  // namespace tumon
