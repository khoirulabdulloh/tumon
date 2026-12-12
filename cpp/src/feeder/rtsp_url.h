// Builds the address of a network camera from what the user typed. No Windows or FFmpeg headers, so it can be
// unit-tested anywhere.
#pragma once

#include <string>

namespace tumon {

// `address` is "rtsp://host[:port]/path" without a user name or password; they are given separately (UTF-8) and are
// percent-encoded into `url`. Returns false (and leaves `url` alone) if the address is not acceptable: another scheme,
// no host, credentials inside the address, spaces or control characters.
bool ComposeRtspUrl(const std::string& address, const std::string& user, const std::string& password, std::string* url);

// Why a network camera could not be opened, from the error FFmpeg's avformat_open_input returned.
enum class RtspFailure {
    Other,
    Login,        // the camera refused the user name or password (RTSP 401 or 403)
    NotFound,     // the camera answered but has nothing at that path (RTSP 404)
    Unreachable,  // no answer: host not found, connection refused, timed out, network down
};
// Takes FFmpeg's numbers without its headers (its error tags and Windows' errno and Winsock codes), so it can be
// unit-tested anywhere.
RtspFailure ClassifyRtspError(int averror);

}  // namespace tumon
