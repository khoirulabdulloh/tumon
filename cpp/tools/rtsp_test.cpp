// tumon_rtsp_test: reads a network camera address and checks that pictures arrive. Meant for the local test server
// (tools/rtsp_test_server.py), whose picture is white on the left and black on the right.
//
//   tumon_rtsp_test.exe rtsp://127.0.0.1:8554/test USER PASSWORD [--expect-failure]
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

#include "../src/feeder/camera_feeder.h"
#include "../src/feeder/rtsp_source.h"
#include "../src/feeder/rtsp_url.h"

int main(int argc, char** argv) {
    if (argc < 4) {
        std::printf("usage: tumon_rtsp_test ADDRESS USER PASSWORD [--expect-failure]\n");
        return 64;
    }
    if (!tumon::RtspSource::Supported()) {
        std::printf("built without FFmpeg\n");
        return 2;
    }
    const bool expectFailure = argc > 4 && std::strcmp(argv[4], "--expect-failure") == 0;
    std::string url;
    if (!tumon::ComposeRtspUrl(argv[1], argv[2], argv[3], &url)) {
        std::printf("address refused\n");
        return 2;
    }
    tumon::RtspSource source;
    if (FAILED(source.Open(url))) return 1;
    int pictures = 0;
    HRESULT hr = S_OK;
    const ULONGLONG start = GetTickCount64();
    ULONGLONG first = 0;
    while (GetTickCount64() - start < 15000 && SUCCEEDED(hr) && pictures < 20) {
        bool changed = false;
        hr = source.Update(&changed);
        if (changed) {
            if (!first) first = GetTickCount64() - start;
            ++pictures;
        }
        Sleep(10);
    }
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %-55s %s\n", what, ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    };
    if (expectFailure) {
        std::printf("status 0x%08lX\n", static_cast<unsigned long>(hr));
        check(pictures == 0 && FAILED(hr), "no picture and an error is reported");
    } else {
        std::printf("pictures: %d, first after %llu ms, status 0x%08lX\n", pictures, first, static_cast<unsigned long>(hr));
        check(pictures >= 20, "pictures arrive");
        const auto& p = source.Picture();
        check(p.size() == 1280u * 720u * 2u, "picture is 1280x720 YUY2");
        if (p.size() == 1280u * 720u * 2u) {
            auto luma = [&](int x, int y) { return static_cast<int>(p[static_cast<size_t>(y) * 2560 + static_cast<size_t>(x) * 2]); };
            std::printf("luma left %d, right %d, top edge %d\n", luma(320, 360), luma(960, 360), luma(640, 10));
            check(luma(320, 360) > 200 && luma(960, 360) < 50, "left half white, right half black");
            check(luma(320, 10) < 20, "black bar above (picture keeps its shape)");
        }
    }
    // The same address through the engine the app uses, in preview mode. Set TUMON_CHANNEL_NAME to keep this apart
    // from a running Tumon.
    {
        std::atomic<int> shown{0};
        std::atomic<int> state{-1};
        tumon::FeederOptions options;
        options.kind = tumon::SourceKind::Network;
        options.url = url;
        options.camera = L"test camera";
        options.onPicture = [&](const uint8_t*, int, int, int) { ++shown; };
        tumon::CameraFeeder feeder;
        feeder.SetPreview(true);
        feeder.Start(options, [&](const tumon::FeederStatus& s) { state = static_cast<int>(s.state); });
        // A dead address is only given up on after the source's 10 second limit.
        Sleep(expectFailure ? 13000 : 7000);
        if (expectFailure) {
            check(shown == 0 && state == static_cast<int>(tumon::FeederState::CameraProblem), "engine reports the problem");
        } else {
            std::printf("engine pictures in about 7 seconds: %d\n", shown.load());
            check(shown > 60 && state == static_cast<int>(tumon::FeederState::Streaming), "engine delivers a steady stream");
        }
        const ULONGLONG stopping = GetTickCount64();
        feeder.Stop();
        check(GetTickCount64() - stopping < 3000, "engine stops quickly");
    }
    const ULONGLONG closing = GetTickCount64();
    source.Close();
    check(GetTickCount64() - closing < 3000, "closes quickly");
    std::printf(failures ? "RESULT: FAILURES\n" : "RESULT: ok\n");
    return failures ? 1 : 0;
}
