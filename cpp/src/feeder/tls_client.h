// A TLS client on top of a socket the caller reads and writes, using Schannel (the TLS of Windows). Used for the
// phone camera (ADR 0008, docs/phone-protocol.md): the phone has a self-signed certificate, so it is not checked
// against any authority; instead the caller compares its fingerprint with the one remembered when the phone was
// first paired.
#pragma once

#include <windows.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace tumon {

class TlsClient {
public:
    TlsClient();
    ~TlsClient();
    TlsClient(const TlsClient&) = delete;
    TlsClient& operator=(const TlsClient&) = delete;

    // Starts the handshake: `out` gets the bytes to send to the server.
    HRESULT Start(std::vector<uint8_t>* out);
    // Feeds bytes from the server during the handshake. `out` gets bytes to send (possibly none); send them whatever
    // the result. `done` becomes true
    // when the handshake has finished; bytes after it are kept and given by the first Decrypt. S_FALSE: more bytes
    // are needed.
    HRESULT Step(const uint8_t* data, size_t size, std::vector<uint8_t>* out, bool* done);

    // SHA-256 of the server's certificate (DER), after the handshake. Empty before.
    const std::vector<uint8_t>& Fingerprint() const { return fingerprint_; }

    // Encrypts `size` bytes into `out` (replacing its contents), ready to send.
    HRESULT Encrypt(const uint8_t* data, size_t size, std::vector<uint8_t>* out);
    // Feeds bytes from the server; appends what could be decrypted to `plain`. S_FALSE: the server closed the
    // connection. Failure: the data is broken.
    HRESULT Decrypt(const uint8_t* data, size_t size, std::vector<uint8_t>* plain);

private:
    struct State;
    std::unique_ptr<State> state_;
    std::vector<uint8_t> fingerprint_;
};

}  // namespace tumon
