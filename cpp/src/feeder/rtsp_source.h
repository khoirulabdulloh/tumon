// Reads a network camera over RTSP with FFmpeg (LGPL, linked as DLLs) and gives the pictures as YUY2 of a fixed
// size. Only built when FFmpeg is available (TUMON_WITH_RTSP); otherwise Open() reports that it is not supported.
#pragma once

#include <windows.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace tumon {

// What Update() reports when the camera cannot be opened, so the app can say what to check.
inline const HRESULT kRtspLogin = HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);           // user name or password refused
inline const HRESULT kRtspNotFound = HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND);        // nothing at that path
inline const HRESULT kRtspUnreachable = HRESULT_FROM_WIN32(ERROR_HOST_UNREACHABLE);   // no answer from the camera

class RtspSource {
public:
    static constexpr int kWidth = 1280;
    static constexpr int kHeight = 720;

    RtspSource();
    ~RtspSource();
    RtspSource(const RtspSource&) = delete;
    RtspSource& operator=(const RtspSource&) = delete;

    static bool Supported();

    // `url` may hold the user name and password (see rtsp_url.h); it is never logged. Returns at once: connecting
    // and decoding happen on a thread of their own.
    HRESULT Open(const std::string& url);
    void Close();
    bool IsOpen() const { return state_ != nullptr; }

    // Takes the newest decoded picture, if there is a newer one. Fails when the camera cannot be reached, refuses
    // the credentials or stops sending.
    HRESULT Update(bool* changed);
    // kWidth x kHeight YUY2, tightly packed. Empty until the first picture arrived.
    const std::vector<uint8_t>& Picture() const { return picture_; }

private:
    struct State;
    std::unique_ptr<State> state_;
    std::vector<uint8_t> picture_;
};

}  // namespace tumon
