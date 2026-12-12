// Reads the Tumon phone app over TCP (docs/phone-protocol.md, ADR 0008) and gives the pictures as YUY2 of a fixed
// size. Works the same over Wi-Fi and over USB (tethering, or adb forward to 127.0.0.1). Decoding uses FFmpeg, so it
// is only built with it (TUMON_WITH_RTSP); otherwise Open() reports that it is not supported.
#pragma once

#include <windows.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "phone_protocol.h"

namespace tumon {

// Errors that need the user, as returned by PhoneSource::Update(). The feeder does not try again after these.
inline const HRESULT kPhoneWrongCode = HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
inline const HRESULT kPhoneLocked = HRESULT_FROM_WIN32(ERROR_ACCOUNT_LOCKED_OUT);
// The phone's certificate is not the one remembered: another phone at that address, or the app was reinstalled. The
// code is not sent. The user must pair again (forget the remembered phone).
inline const HRESULT kPhoneCertChanged = SEC_E_WRONG_PRINCIPAL;
// The phone answers but another laptop is using it; tried again.
inline const HRESULT kPhoneBusy = HRESULT_FROM_WIN32(ERROR_BUSY);

class PhoneSource {
public:
    static constexpr int kWidth = 1280;
    static constexpr int kHeight = 720;

    PhoneSource();
    ~PhoneSource();
    PhoneSource(const PhoneSource&) = delete;
    PhoneSource& operator=(const PhoneSource&) = delete;

    static bool Supported();

    // `address` is what the user typed ("host", "host:port", "[ipv6]:port"); `code` is the six digits shown on the
    // phone. `pin` is the phone's certificate fingerprint remembered from the first pairing (FingerprintHex), or empty
    // to accept the phone's certificate this time (it is then given by Fingerprint() for the caller to remember).
    // None of them is logged. The connection is TLS (docs/phone-protocol.md). Returns at once: connecting and decoding happen on a thread of their own. Fails at
    // once (E_INVALIDARG) for an address or code that cannot be right.
    HRESULT Open(const std::string& address, const std::string& code, const std::string& pin = std::string());
    void Close();
    bool IsOpen() const { return state_ != nullptr; }

    // Takes the newest decoded picture, if there is a newer one. Fails when the phone cannot be reached, refuses the
    // code (kPhoneWrongCode, kPhoneLocked), has another certificate (kPhoneCertChanged), is busy (kPhoneBusy) or stops sending.
    HRESULT Update(bool* changed);
    // The phone's certificate fingerprint (hex), once the phone has accepted the code; empty before.
    std::string Fingerprint() const;
    // The phone's camera controls (protocol version 3) and a number that changes whenever they do. Empty before the
    // phone sent them, and always with an older phone app.
    std::vector<PhoneControl> Controls() const;
    unsigned ControlsChange() const;
    // Asks the phone to change a control. Sent soon on the connection's thread; ignored by an older phone app.
    void SetControl(PhoneControlId id, int32_t value);
    // kWidth x kHeight YUY2, tightly packed. Empty until the first picture arrived.
    const std::vector<uint8_t>& Picture() const { return picture_; }

private:
    struct State;
    std::unique_ptr<State> state_;
    std::vector<uint8_t> picture_;
};

}  // namespace tumon
