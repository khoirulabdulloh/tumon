// Checks for building a network camera address.
#include <cstdio>
#include <string>

#include "../src/feeder/rtsp_url.h"

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

}  // namespace

int main() {
    std::string url;
    Check(tumon::ComposeRtspUrl("rtsp://192.168.1.20:554/stream1", "", "", &url) && url == "rtsp://192.168.1.20:554/stream1",
          "address without credentials is unchanged");
    Check(tumon::ComposeRtspUrl("RTSP://cam/stream2", "admin", "secret", &url) && url == "rtsp://admin:secret@cam/stream2",
          "credentials are put into the address");
    Check(tumon::ComposeRtspUrl("rtsp://cam/s", "me@home", "p@ss:w/rd #1", &url) &&
              url == "rtsp://me%40home:p%40ss%3Aw%2Frd%20%231@cam/s",
          "special characters in credentials are encoded");
    url = "unchanged";
    Check(!tumon::ComposeRtspUrl("http://cam/", "", "", &url), "other scheme refused");
    Check(!tumon::ComposeRtspUrl("file:///c:/x", "", "", &url), "file address refused");
    Check(!tumon::ComposeRtspUrl("rtsp://", "", "", &url), "no host refused");
    Check(!tumon::ComposeRtspUrl("rtsp:///stream1", "", "", &url), "empty host refused");
    Check(!tumon::ComposeRtspUrl("rtsp://a:b@cam/s", "", "", &url), "credentials inside the address refused");
    Check(!tumon::ComposeRtspUrl("rtsp://cam/a b", "", "", &url), "space refused");
    Check(!tumon::ComposeRtspUrl("rtsp://cam/a\r\nX: y", "", "", &url), "line breaks refused");
    Check(url == "unchanged", "a refused address changes nothing");

    using tumon::RtspFailure;
    auto tag = [](int a, int b, int c, int d) { return -(a | (b << 8) | (c << 16) | (d << 24)); };
    Check(tumon::ClassifyRtspError(tag(0xF8, '4', '0', '1')) == RtspFailure::Login, "401 is a refused account");
    Check(tumon::ClassifyRtspError(tag(0xF8, '4', '0', '3')) == RtspFailure::Login, "403 is a refused account");
    Check(tumon::ClassifyRtspError(tag(0xF8, '4', '0', '4')) == RtspFailure::NotFound, "404 is a wrong path");
    Check(tumon::ClassifyRtspError(tag('E', 'X', 'I', 'T')) == RtspFailure::Unreachable, "no answer in time");
    Check(tumon::ClassifyRtspError(-10061) == RtspFailure::Unreachable, "connection refused (Winsock)");
    Check(tumon::ClassifyRtspError(-107) == RtspFailure::Unreachable, "connection refused (errno)");
    Check(tumon::ClassifyRtspError(-10060) == RtspFailure::Unreachable, "timed out");
    Check(tumon::ClassifyRtspError(-5) == RtspFailure::Unreachable, "host name not found");
    Check(tumon::ClassifyRtspError(tag(0xF8, '5', 'X', 'X')) == RtspFailure::Other, "a camera error is something else");
    Check(tumon::ClassifyRtspError(-22) == RtspFailure::Other, "invalid data is something else");
    if (g_failures == 0) std::printf("All address checks passed.\n");
    return g_failures == 0 ? 0 : 1;
}
