// tumon_feeder: the console version of the Tumon feeder. Reads a real camera and hands its pictures to the
// "Tumon Camera". The app (tumon.exe) does the same with a window; the engine is src/feeder/camera_feeder.cpp.
//
//   tumon_feeder.exe --list                         list the cameras that can be used
//   tumon_feeder.exe --device NAME                  feed from the camera whose name contains NAME
//   tumon_feeder.exe --index N                      feed from camera number N of the --list output
//   tumon_feeder.exe --screen N                     share screen number N (0 is the main screen)
//   tumon_feeder.exe --window TITLE                 share the first window whose title contains TITLE
//   ... --inset NAME                                with a screen, window or network source: camera NAME in the corner
//   tumon_feeder.exe --rtsp rtsp://HOST/PATH        network camera; user and password from the environment
//                                                   variables TUMON_RTSP_USER and TUMON_RTSP_PASSWORD
//   tumon_feeder.exe --find-phones                  list the Tumon phones announcing themselves on the network
//   tumon_feeder.exe --phone HOST[:PORT]            the Tumon phone app; the six-digit code shown on the phone
//                                                   from the environment variable TUMON_PHONE_CODE; with
//                                                   TUMON_PHONE_PIN only the phone with that certificate
//   tumon_feeder.exe --phone-usb                    the same over a USB cable: runs adb forward first (needs
//                                                   adb and USB debugging on the phone)
//   options: --width W --height H --fps F           preferred picture (default 1280x720 at 30)
//            --seconds N                            stop after N seconds
//            --always                               keep the camera on even when nobody uses Tumon Camera
//
// The real camera is opened only while some program is using Tumon Camera. Ctrl+C ends the program.
#include <windows.h>

#include <mfapi.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../src/feeder/camera_feeder.h"
#include "../src/feeder/phone_finder.h"
#include "../src/feeder/phone_protocol.h"
#include "../src/feeder/phone_source.h"
#include "../src/feeder/phone_usb.h"
#include "../src/feeder/rtsp_url.h"
#include "../src/feeder/screen_capture.h"

namespace {

std::atomic<bool> g_stop{false};

BOOL WINAPI OnCtrl(DWORD) {
    g_stop = true;
    return TRUE;
}

void Print(const tumon::FeederStatus& s) {
    switch (s.state) {
        case tumon::FeederState::Waiting: wprintf(L"Waiting for a program to use Tumon Camera (real camera closed).\n"); break;
        case tumon::FeederState::Streaming:
            if (s.picturesPerSecond > 0) {
                wprintf(L"  %.1f pictures/s sent, %ld program(s) using Tumon Camera\n", s.picturesPerSecond, s.consumers);
            } else {
                wprintf(L"Camera opened: %s, %ux%u (converted to YUY2)\n", s.camera.c_str(), s.width, s.height);
                if (!s.phoneFingerprint.empty()) wprintf(L"Phone certificate: %hs (set TUMON_PHONE_PIN to it)\n", s.phoneFingerprint.c_str());
            }
            break;
        case tumon::FeederState::CameraProblem:
            if (s.error == tumon::kPhoneCertChanged) {
                wprintf(L"The phone's certificate is not the remembered one (TUMON_PHONE_PIN). Start again without it to pair.\n");
                break;
            }
            if (s.error == tumon::kPhoneWrongCode || s.error == tumon::kPhoneLocked) {
                wprintf(L"The phone refused the code (0x%08X). Check TUMON_PHONE_CODE against the phone and start again.\n",
                        static_cast<unsigned>(s.error));
                break;
            }
            wprintf(L"The camera could not be used (0x%08X); will try again. Check Windows privacy settings and other apps.\n",
                    static_cast<unsigned>(s.error));
            break;
        case tumon::FeederState::CameraMissing: wprintf(L"No camera matches that name; still looking.\n"); break;
        case tumon::FeederState::AlreadyRunning:
            wprintf(L"Another tumon_feeder or the Tumon app is already feeding this camera channel. One is enough: close it first.\n");
            break;
        case tumon::FeederState::Stopped: wprintf(L"Stopped. %llu pictures sent.\n", s.sent); break;
    }
    fflush(stdout);
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    tumon::FeederOptions options;
    bool list = false;
    int index = -1;
    int screen = -1;
    std::wstring windowTitle;
    std::wstring address;
    std::wstring phone;
    int seconds = 0;
    for (int i = 1; i < argc; ++i) {
        const std::wstring a = argv[i];
        auto next = [&]() -> const wchar_t* { return i + 1 < argc ? argv[++i] : L""; };
        if (a == L"--find-phones") {
            const std::vector<tumon::FoundPhone> phones = tumon::FindPhones(3000);
            if (phones.empty()) wprintf(L"No phone found. Press Start in the Tumon app on the phone.\n");
            for (const tumon::FoundPhone& p : phones) wprintf(L"%hs  %hs\n", p.address.c_str(), p.name.c_str());
            return 0;
        }
        if (a == L"--list") list = true;
        else if (a == L"--device") options.camera = next();
        else if (a == L"--index") index = _wtoi(next());
        else if (a == L"--screen") screen = _wtoi(next());
        else if (a == L"--window") windowTitle = next();
        else if (a == L"--rtsp") address = next();
        else if (a == L"--phone") phone = next();
        else if (a == L"--phone-usb") {
            const tumon::UsbForward forward = tumon::ForwardPhoneOverUsb();
            if (!forward.adbFound) {
                wprintf(L"adb not found. Install Android's platform tools or put adb.exe on PATH.\n");
                return 1;
            }
            if (forward.outcome != tumon::AdbOutcome::Ok) {
                wprintf(L"adb forward failed: %hs\n", forward.output.c_str());
                return 1;
            }
            phone.assign(forward.address.begin(), forward.address.end());
        }
        else if (a == L"--inset") options.insetCamera = next();
        else if (a == L"--width") options.width = static_cast<UINT32>(_wtoi(next()));
        else if (a == L"--height") options.height = static_cast<UINT32>(_wtoi(next()));
        else if (a == L"--fps") options.fps = static_cast<UINT32>(_wtoi(next()));
        else if (a == L"--seconds") seconds = _wtoi(next());
        else if (a == L"--always") options.always = true;
        else {
            list = false;
            options.camera.clear();
            index = -1;
            screen = -1;
            windowTitle.clear();
            address.clear();
            phone.clear();
            break;
        }
    }
    if (!list && options.camera.empty() && index < 0 && screen < 0 && windowTitle.empty() && address.empty() &&
        phone.empty()) {
        wprintf(L"Usage: tumon_feeder.exe --list | --device NAME | --index N | --screen N | --window TITLE | --rtsp ADDRESS | --phone HOST[:PORT] | --phone-usb | --find-phones  [--width W --height H --fps F --seconds N --always]\n");
        return 64;
    }
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) || FAILED(MFStartup(MF_VERSION))) {
        wprintf(L"Could not start COM or Media Foundation.\n");
        return 1;
    }

    const std::vector<std::wstring> cameras = tumon::ListSourceCameras();
    if (list) {
        for (size_t i = 0; i < cameras.size(); ++i) wprintf(L"%zu: %s\n", i, cameras[i].c_str());
        MFShutdown();
        CoUninitialize();
        return 0;
    }
    if (index >= 0) {
        if (static_cast<size_t>(index) >= cameras.size()) {
            wprintf(L"There is no camera number %d. Use --list.\n", index);
            MFShutdown();
            CoUninitialize();
            return 2;
        }
        options.camera = cameras[index];
    }
    MFShutdown();
    CoUninitialize();

    auto utf8 = [](const wchar_t* w) {
        if (!w || !*w) return std::string();
        std::string out(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr)), '\0');
        WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), static_cast<int>(out.size()), nullptr, nullptr);
        out.pop_back();
        return out;
    };
    if (!phone.empty()) {
        wchar_t code[16] = L"";
        GetEnvironmentVariableW(L"TUMON_PHONE_CODE", code, 16);
        std::string host;
        uint16_t port = 0;
        options.url = utf8(phone.c_str());
        options.phoneCode = utf8(code);
        wchar_t pin[80] = L"";
        GetEnvironmentVariableW(L"TUMON_PHONE_PIN", pin, 80);
        options.phonePin = utf8(pin);
        if (!tumon::ParsePhoneAddress(options.url, &host, &port) || !tumon::IsPhoneCode(options.phoneCode)) {
            wprintf(L"Give the phone as HOST or HOST:PORT, and its six-digit code in TUMON_PHONE_CODE.\n");
            return 2;
        }
        options.kind = tumon::SourceKind::Phone;
        options.camera = L"phone";
    } else if (!address.empty()) {
        wchar_t user[256] = L"", password[256] = L"";
        GetEnvironmentVariableW(L"TUMON_RTSP_USER", user, 256);
        GetEnvironmentVariableW(L"TUMON_RTSP_PASSWORD", password, 256);
        if (!tumon::ComposeRtspUrl(utf8(address.c_str()), utf8(user), utf8(password), &options.url)) {
            wprintf(L"The address must look like rtsp://host:554/path, without a user name inside.\n");
            return 2;
        }
        options.kind = tumon::SourceKind::Network;
        options.camera = L"network camera";
    } else if (screen >= 0) {
        const std::vector<tumon::ScreenInfo> screens = tumon::ListScreens();
        if (static_cast<size_t>(screen) >= screens.size()) {
            wprintf(L"There is no screen number %d.\n", screen);
            return 2;
        }
        options.kind = tumon::SourceKind::Screen;
        options.monitor = screens[screen].monitor;
        options.camera = L"screen " + std::to_wstring(screen);
    } else if (!windowTitle.empty()) {
        for (const tumon::WindowInfo& w : tumon::ListWindows()) {
            if (w.title.find(windowTitle) != std::wstring::npos) {
                options.kind = tumon::SourceKind::Window;
                options.window = w.window;
                options.camera = w.title;
                break;
            }
        }
        if (!options.window) {
            wprintf(L"No window title contains that text.\n");
            return 2;
        }
    }

    SetConsoleCtrlHandler(OnCtrl, TRUE);
    std::atomic<bool> refused{false};
    tumon::CameraFeeder feeder;
    feeder.Start(options, [&](const tumon::FeederStatus& s) {
        if (s.state == tumon::FeederState::AlreadyRunning) refused = true;
        Print(s);
    });

    const ULONGLONG deadline = seconds > 0 ? GetTickCount64() + static_cast<ULONGLONG>(seconds) * 1000 : 0;
    while (!g_stop && !refused && (deadline == 0 || GetTickCount64() < deadline)) Sleep(100);
    feeder.Stop();
    return refused ? 65 : 0;
}
