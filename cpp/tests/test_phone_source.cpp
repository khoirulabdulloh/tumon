// Checks the phone camera source end to end against a pretend phone on this computer (127.0.0.1), over TLS: the
// right code gives pictures, a wrong code is refused and not tried again, another phone's certificate is refused
// before the code is sent, and a phone that is not there is reported.
// Needs FFmpeg (TUMON_WITH_RTSP).
#include <winsock2.h>
#include <ws2tcpip.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "../src/feeder/camera_feeder.h"
#include "../src/feeder/phone_protocol.h"
#include "../src/feeder/phone_source.h"
#include "h264_ipcm.h"
#include "tls_test_server.h"

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
    std::printf("  %-60s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) ++g_failures;
}

void Append32(std::vector<uint8_t>* out, uint32_t v) {
    for (int i = 3; i >= 0; --i) out->push_back(static_cast<uint8_t>(v >> (i * 8)));
}

std::vector<uint8_t> Packet(uint8_t flags, uint64_t time, const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> out;
    Append32(&out, static_cast<uint32_t>(payload.size()));
    out.push_back(flags);
    for (int i = 7; i >= 0; --i) out.push_back(static_cast<uint8_t>(time >> (i * 8)));
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

bool SendAll(SOCKET s, const std::vector<uint8_t>& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const int n = send(s, reinterpret_cast<const char*>(data.data() + sent), static_cast<int>(data.size() - sent), 0);
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

// Accepts laptops one after another; the code is "123456". `newest` is the newest protocol version it knows: 3 sends
// camera controls and takes changes, 2 is an older phone app (it closes without a word on a newer hello).
class PretendPhone {
public:
    explicit PretendPhone(uint8_t newest = 3) : newest_(newest) {}
    bool Start() {
        if (!certificate_.Create()) return false;
        listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        if (bind(listener_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 || listen(listener_, 4) != 0) return false;
        int size = sizeof(address);
        getsockname(listener_, reinterpret_cast<sockaddr*>(&address), &size);
        port_ = ntohs(address.sin_port);
        thread_ = std::thread([this] { Serve(); });
        return true;
    }
    void Stop() {
        stop_ = true;
        closesocket(listener_);
        if (thread_.joinable()) thread_.join();
    }
    uint16_t Port() const { return port_; }
    int Hellos() const { return hellos_; }
    int LastVersion() const { return lastVersion_; }
    // The last control change the laptop sent: id * 1000 + value, or -1.
    int LastSet() const { return lastSet_; }

private:
    void Serve() {
        while (!stop_) {
            SOCKET s = accept(listener_, nullptr, nullptr);
            if (s == INVALID_SOCKET) return;
            tumon_test::TlsTestSession tls(s, certificate_.Credentials());
            uint8_t hello[tumon::kPhoneHelloSize];
            if (tls.Handshake() && tls.Read(hello, sizeof(hello))) {
                ++hellos_;
                const uint8_t version = hello[8];
                lastVersion_ = version;
                const bool known = memcmp(hello, "TUMONPH1", 8) == 0 && version >= 2 && version <= newest_;
                const bool right = known && memcmp(hello + 10, "123456", 6) == 0;
                std::vector<uint8_t> reply = {'T', 'U', 'M', 'O', 'N', 'P', 'H', '1', static_cast<uint8_t>(right ? 0 : 1), 0,
                                              0, tumon_test::kIpcmWidth, 0, tumon_test::kIpcmHeight};
                if (known && tls.Write(reply) && right) {
                    bool ok = tls.Write(Packet(tumon::kPhoneConfig, 0, tumon_test::IpcmConfig()));
                    if (ok && version >= 3) {
                        ok = tls.Write(Packet(tumon::kPhoneControls, 0,
                                              tumon::BuildPhoneControls({{tumon::PhoneControlId::Zoom, 100, 400, 100},
                                                                         {tumon::PhoneControlId::Torch, 0, 1, 0}})));
                    }
                    for (int number = 0; ok && !stop_; ++number) {
                        ok = tls.Write(Packet(tumon::kPhoneKeyFrame, number * 100000ull, tumon_test::IpcmKeyFrame(number)));
                        fd_set readable;
                        FD_ZERO(&readable);
                        FD_SET(s, &readable);
                        timeval none{0, 0};
                        uint8_t change[tumon::kPhoneSetSize];
                        if (ok && version >= 3 && select(0, &readable, nullptr, nullptr, &none) > 0) {
                            ok = tls.Read(change, sizeof(change)) && change[0] == 1;
                            if (ok) lastSet_ = change[1] * 1000 + ((change[2] << 24) | (change[3] << 16) | (change[4] << 8) | change[5]);
                        }
                        Sleep(50);
                    }
                }
            }
            shutdown(s, SD_BOTH);
            closesocket(s);
        }
    }

    tumon_test::TlsTestCertificate certificate_;
    SOCKET listener_ = INVALID_SOCKET;
    uint16_t port_ = 0;
    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<int> hellos_{0};
    std::atomic<int> lastVersion_{0};
    std::atomic<int> lastSet_{-1};
    const uint8_t newest_;
};

// Waits for pictures or an error.
HRESULT Read(tumon::PhoneSource* source, int wanted, ULONGLONG limit, int* pictures) {
    HRESULT hr = S_OK;
    *pictures = 0;
    const ULONGLONG start = GetTickCount64();
    while (GetTickCount64() - start < limit && SUCCEEDED(hr) && *pictures < wanted) {
        bool changed = false;
        hr = source->Update(&changed);
        if (changed) ++*pictures;
        Sleep(10);
    }
    return hr;
}

}  // namespace

int main() {
    if (!tumon::PhoneSource::Supported()) {
        std::printf("built without FFmpeg: nothing to check\n");
        return 0;
    }
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
    SetEnvironmentVariableW(L"TUMON_CHANNEL_NAME", L"Local\\TumonCameraFrames-PhoneTest");  // keep apart from a running Tumon

    PretendPhone phone;
    if (!phone.Start()) {
        std::printf("FAIL: cannot listen on 127.0.0.1\n");
        return 1;
    }
    const std::string address = "127.0.0.1:" + std::to_string(phone.Port());

    std::printf("right code\n");
    {
        tumon::PhoneSource source;
        Check(SUCCEEDED(source.Open(address, "123456")), "opens");
        int pictures = 0;
        const HRESULT hr = Read(&source, 10, 10000, &pictures);
        std::printf("  pictures %d, status 0x%08lX\n", pictures, static_cast<unsigned long>(hr));
        Check(SUCCEEDED(hr) && pictures >= 10, "pictures arrive");
        const auto& p = source.Picture();
        Check(p.size() == 1280u * 720u * 2u, "picture is 1280x720 YUY2");
        if (p.size() == 1280u * 720u * 2u) {
            auto luma = [&](int x, int y) { return static_cast<int>(p[static_cast<size_t>(y) * 2560 + static_cast<size_t>(x) * 2]); };
            std::printf("  luma left %d, right %d\n", luma(320, 360), luma(960, 360));
            Check(luma(320, 360) > 200 && luma(960, 360) < 50, "left half white, right half black");
            Check(luma(320, 10) < 20, "black bar above (the picture keeps its shape)");
        }
        const ULONGLONG closing = GetTickCount64();
        source.Close();
        Check(GetTickCount64() - closing < 3000, "closes quickly");
    }

    std::printf("camera controls\n");
    {
        tumon::PhoneSource source;
        Check(SUCCEEDED(source.Open(address, "123456")), "opens");
        int pictures = 0;
        Read(&source, 3, 10000, &pictures);
        const auto controls = source.Controls();
        Check(phone.LastVersion() == 3, "asks for protocol version 3");
        Check(controls.size() == 2 && controls[0].id == tumon::PhoneControlId::Zoom && controls[0].maximum == 400,
              "the phone's controls arrive");
        const unsigned before = source.ControlsChange();
        source.SetControl(tumon::PhoneControlId::Zoom, 250);
        Check(source.ControlsChange() != before && source.Controls()[0].value == 250, "a change shows at once");
        const ULONGLONG start = GetTickCount64();
        while (phone.LastSet() != 2250 && GetTickCount64() - start < 3000) Read(&source, 1, 100, &pictures);
        Check(phone.LastSet() == 2250, "the change reaches the phone");
    }

    std::printf("older phone app\n");
    {
        PretendPhone old(2);
        Check(old.Start(), "older phone listens");
        tumon::PhoneSource source;
        Check(SUCCEEDED(source.Open("127.0.0.1:" + std::to_string(old.Port()), "123456")), "opens");
        int pictures = 0;
        const HRESULT hr = Read(&source, 3, 10000, &pictures);
        Check(SUCCEEDED(hr) && pictures >= 3, "pictures arrive from an older phone app");
        Check(old.LastVersion() == 2 && old.Hellos() == 2, "tried version 3, then 2");
        Check(source.Controls().empty(), "no controls from an older phone app");
        source.Close();
        old.Stop();
    }

    std::printf("pairing\n");
    std::string pin;
    {
        tumon::PhoneSource source;
        Check(SUCCEEDED(source.Open(address, "123456")), "opens without a remembered certificate");
        int pictures = 0;
        const HRESULT hr = Read(&source, 3, 10000, &pictures);
        pin = source.Fingerprint();
        Check(SUCCEEDED(hr) && pictures >= 3 && pin.size() == 64, "pairs and gives the certificate fingerprint");
    }
    {
        tumon::PhoneSource source;
        Check(SUCCEEDED(source.Open(address, "123456", pin)), "opens with the remembered certificate");
        int pictures = 0;
        const HRESULT hr = Read(&source, 3, 10000, &pictures);
        Check(SUCCEEDED(hr) && pictures >= 3, "the paired phone is accepted");
    }
    {
        const int before = phone.Hellos();
        tumon::PhoneSource source;
        Check(SUCCEEDED(source.Open(address, "123456", std::string(64, '0'))), "opens with another certificate");
        int pictures = 0;
        const HRESULT hr = Read(&source, 1, 6000, &pictures);
        Check(pictures == 0 && hr == tumon::kPhoneCertChanged, "another phone is refused");
        Sleep(300);
        Check(phone.Hellos() == before, "the code is not sent to another phone");
    }

    std::printf("wrong code\n");
    {
        tumon::PhoneSource source;
        Check(SUCCEEDED(source.Open(address, "000000")), "opens");
        int pictures = 0;
        const HRESULT hr = Read(&source, 1, 6000, &pictures);
        Check(pictures == 0 && hr == tumon::kPhoneWrongCode, "refused with the wrong-code error");
    }

    std::printf("refused at once\n");
    {
        tumon::PhoneSource source;
        Check(source.Open("not an address", "123456") == E_INVALIDARG, "bad address");
        Check(source.Open(address, "12345") == E_INVALIDARG, "short code");
    }

    std::printf("engine\n");
    {
        std::atomic<int> shown{0};
        std::atomic<int> state{-1};
        std::atomic<long> error{S_OK};
        tumon::FeederOptions options;
        options.kind = tumon::SourceKind::Phone;
        options.url = address;
        options.phoneCode = "123456";
        options.camera = L"test phone";
        options.onPicture = [&](const uint8_t*, int, int, int) { ++shown; };
        tumon::CameraFeeder feeder;
        feeder.SetPreview(true);
        feeder.Start(options, [&](const tumon::FeederStatus& s) {
            if (s.state == tumon::FeederState::Stopped) return;  // keep what was seen while running
            state = static_cast<int>(s.state);
            error = s.error;
        });
        Sleep(5000);
        std::printf("  engine pictures in about 5 seconds: %d\n", shown.load());
        Check(shown > 40 && state == static_cast<int>(tumon::FeederState::Streaming), "delivers a steady stream");
        feeder.Stop();

        shown = 0;
        const int before = phone.Hellos();
        options.phoneCode = "999999";
        feeder.Start(options, [&](const tumon::FeederStatus& s) {
            if (s.state == tumon::FeederState::Stopped) return;  // keep what was seen while running
            state = static_cast<int>(s.state);
            error = s.error;
        });
        Sleep(5000);
        const ULONGLONG stopping = GetTickCount64();
        feeder.Stop();
        Check(GetTickCount64() - stopping < 3000, "stops quickly");
        std::printf("  tries with the wrong code: %d\n", phone.Hellos() - before);
        Check(shown == 0 && error == tumon::kPhoneWrongCode, "reports the wrong code");
        Check(phone.Hellos() - before == 1, "does not try the wrong code again");
    }

    phone.Stop();

    std::printf("no phone there\n");
    {
        tumon::PhoneSource source;
        Check(SUCCEEDED(source.Open(address, "123456")), "opens");  // the pretend phone has stopped listening
        int pictures = 0;
        const HRESULT hr = Read(&source, 1, 8000, &pictures);
        Check(pictures == 0 && FAILED(hr), "reports that the phone cannot be reached");
    }

    std::printf(g_failures ? "RESULT: FAILURES\n" : "RESULT: ok\n");
    return g_failures ? 1 : 0;
}
