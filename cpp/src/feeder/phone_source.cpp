#include <winsock2.h>
#include <ws2tcpip.h>

#include "phone_source.h"

#include "phone_protocol.h"

#ifdef TUMON_WITH_RTSP

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

#pragma warning(push)
#pragma warning(disable : 4244 4267 4100)
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/log.h>
#include <libswscale/swscale.h>
}
#pragma warning(pop)

#include "ffmpeg_yuy2.h"
#include "tls_client.h"

namespace tumon {

namespace {

constexpr ULONGLONG kConnectLimitMs = 5000;   // to reach the phone and hear its answer
constexpr ULONGLONG kSilenceLimitMs = 10000;  // nothing from the phone for this long = give up (it sends keep-alives)
// The phone closed the connection after a version 3 hello without answering: an older phone app. Never leaves this file.
constexpr HRESULT kTryOlderVersion = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);

bool StartWinsock() {
    static const bool started = [] {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return started;
}

}  // namespace

struct PhoneSource::State {
    std::string host;
    uint16_t port = 0;
    std::string code;
    std::string pin;          // the fingerprint remembered for this phone (hex), or empty the first time
    std::string fingerprint;  // the fingerprint seen, once the phone accepted the code; guarded by lock
    std::thread thread;
    std::atomic<bool> stop{false};
    std::atomic<long> error{S_OK};  // set once, when the thread gives up

    uint8_t version = kPhoneVersion;  // lowered to kPhoneOldVersion for an older phone app

    std::mutex lock;
    std::vector<uint8_t> latest;  // guarded by lock
    bool fresh = false;
    std::vector<PhoneControl> controls;  // guarded by lock
    unsigned controlsChange = 0;
    std::vector<std::pair<PhoneControlId, int32_t>> pending;  // changes not sent yet; guarded by lock

    void Run();
    HRESULT Connect(SOCKET* out);
    // Waits until the socket can be read (or written), the stop flag is set or `limit` passes. 1 ready, 0 not yet,
    // -1 failed.
    int Wait(SOCKET s, bool write, ULONGLONG until);
    HRESULT Stream(SOCKET s);
    bool SendAll(SOCKET s, const std::vector<uint8_t>& data, ULONGLONG until);
};

int PhoneSource::State::Wait(SOCKET s, bool write, ULONGLONG until) {
    while (!stop) {
        const ULONGLONG now = GetTickCount64();
        if (now >= until) return 0;
        fd_set ready, failed;
        FD_ZERO(&ready);
        FD_ZERO(&failed);
        FD_SET(s, &ready);
        FD_SET(s, &failed);
        timeval step{0, 100 * 1000};  // look at the stop flag ten times a second
        const int n = select(0, write ? nullptr : &ready, write ? &ready : nullptr, &failed, &step);
        if (n == SOCKET_ERROR || FD_ISSET(s, &failed)) return -1;
        if (n > 0) return 1;
    }
    return 0;
}

HRESULT PhoneSource::State::Connect(SOCKET* out) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* found = nullptr;
    char service[8];
    sprintf_s(service, "%u", static_cast<unsigned>(port));
    if (getaddrinfo(host.c_str(), service, &hints, &found) != 0 || !found) return HRESULT_FROM_WIN32(ERROR_HOST_UNREACHABLE);

    HRESULT result = HRESULT_FROM_WIN32(ERROR_CONNECTION_UNAVAIL);
    for (addrinfo* a = found; a && !stop; a = a->ai_next) {
        SOCKET s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (s == INVALID_SOCKET) continue;
        u_long nonBlocking = 1;
        ioctlsocket(s, FIONBIO, &nonBlocking);
        const BOOL noDelay = TRUE;
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
        const int started = connect(s, a->ai_addr, static_cast<int>(a->ai_addrlen));
        bool connected = started == 0;
        if (!connected && WSAGetLastError() == WSAEWOULDBLOCK) {
            connected = Wait(s, true, GetTickCount64() + kConnectLimitMs) == 1;
        }
        if (connected) {
            *out = s;
            result = S_OK;
            break;
        }
        closesocket(s);
    }
    freeaddrinfo(found);
    return result;
}

bool PhoneSource::State::SendAll(SOCKET s, const std::vector<uint8_t>& data, ULONGLONG until) {
    size_t sent = 0;
    while (sent < data.size()) {
        const int n = send(s, reinterpret_cast<const char*>(data.data() + sent), static_cast<int>(data.size() - sent), 0);
        if (n > 0) {
            sent += static_cast<size_t>(n);
        } else if (n == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) {
            if (Wait(s, true, until) != 1) return false;
        } else {
            return false;
        }
    }
    return true;
}

HRESULT PhoneSource::State::Stream(SOCKET s) {
    const HRESULT lost = HRESULT_FROM_WIN32(ERROR_CONNECTION_UNAVAIL);
    const ULONGLONG answerBy = GetTickCount64() + kConnectLimitMs;
    std::vector<uint8_t> buffer(64 * 1024);
    auto receive = [&](ULONGLONG until) -> int {  // > 0 bytes in buffer, otherwise failed or too late
        if (Wait(s, false, until) != 1) return -1;
        return recv(s, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0);
    };

    // TLS first (docs/phone-protocol.md, version 2).
    TlsClient tls;
    std::vector<uint8_t> out;
    HRESULT hr = tls.Start(&out);
    if (FAILED(hr)) return hr;
    if (!SendAll(s, out, answerBy)) return lost;
    for (bool done = false; !done;) {
        const int n = receive(answerBy);
        if (n <= 0) return lost;
        out.clear();
        hr = tls.Step(buffer.data(), static_cast<size_t>(n), &out, &done);
        if (!out.empty() && !SendAll(s, out, answerBy)) return lost;
        if (FAILED(hr)) return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);  // not a Tumon phone, or a broken one
    }
    // The phone must be the one paired before; otherwise the code is not even sent.
    const std::string seen = FingerprintHex(tls.Fingerprint());
    if (!pin.empty() && seen != pin) return kPhoneCertChanged;

    // Hello, then the phone's answer.
    if (FAILED(tls.Encrypt(BuildPhoneHello(code, version).data(), kPhoneHelloSize, &out)) || !SendAll(s, out, answerBy)) {
        return lost;
    }
    std::vector<uint8_t> plain;
    if (tls.Decrypt(nullptr, 0, &plain) != S_OK) return lost;  // bytes that came with the end of the handshake
    while (plain.size() < kPhoneReplySize) {
        const int n = receive(answerBy);
        if (n == 0 && version > kPhoneOldVersion) return kTryOlderVersion;  // closed without a word
        if (n < 0) return lost;
        const HRESULT opened = tls.Decrypt(buffer.data(), static_cast<size_t>(n), &plain);
        if (opened == S_FALSE && plain.size() < kPhoneReplySize && version > kPhoneOldVersion) return kTryOlderVersion;
        if (opened != S_OK) return lost;
    }
    PhoneReply reply;
    if (!ParsePhoneReply(plain.data(), plain.size(), &reply)) return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    switch (reply.status) {
        case PhoneReplyStatus::Ok: break;
        case PhoneReplyStatus::WrongCode: return kPhoneWrongCode;
        case PhoneReplyStatus::Locked: return kPhoneLocked;
        case PhoneReplyStatus::Busy: return kPhoneBusy;
    }
    {
        std::lock_guard<std::mutex> hold(lock);
        fingerprint = seen;
    }
    plain.erase(plain.begin(), plain.begin() + kPhoneReplySize);  // the first packets may have come with the reply

    const AVCodec* decoder = avcodec_find_decoder(AV_CODEC_ID_H264);
    AVCodecContext* codec = decoder ? avcodec_alloc_context3(decoder) : nullptr;
    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    SwsContext* scaler = nullptr;
    HRESULT result = HRESULT_FROM_WIN32(ERROR_CONNECTION_UNAVAIL);
    if (codec && packet && frame) {
        codec->flags |= AV_CODEC_FLAG_LOW_DELAY;
        codec->thread_type = FF_THREAD_SLICE;  // frame threads would add delay
        if (avcodec_open2(codec, decoder, nullptr) < 0) {
            avcodec_free_context(&codec);
        }
    }
    if (codec && packet && frame) {
        PhonePacketReader reader;
        PhoneAccessUnits units;
        PhonePacket incoming;
        std::vector<uint8_t> unit, canvas;
        ULONGLONG lastHeard = GetTickCount64();
        bool first = true;
        std::vector<std::pair<PhoneControlId, int32_t>> changes;
        while (!stop) {
            {
                std::lock_guard<std::mutex> hold(lock);
                changes.swap(pending);
            }
            if (version >= kPhoneVersion) {
                bool sent = true;
                for (const auto& change : changes) {
                    const std::vector<uint8_t> message = BuildPhoneSet(change.first, change.second);
                    sent = sent && SUCCEEDED(tls.Encrypt(message.data(), message.size(), &out)) &&
                           SendAll(s, out, GetTickCount64() + kConnectLimitMs);
                }
                if (!sent) break;
            }
            changes.clear();
            if (!first) {
                const int ready = Wait(s, false, GetTickCount64() + 50);  // short, so control changes go out quickly
                if (ready < 0) break;
                if (ready == 0) {
                    if (GetTickCount64() - lastHeard > kSilenceLimitMs) break;
                    continue;
                }
                const int n = recv(s, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0);
                if (n <= 0) break;  // the phone stopped or the connection broke
                lastHeard = GetTickCount64();
                plain.clear();
                const HRESULT opened = tls.Decrypt(buffer.data(), static_cast<size_t>(n), &plain);
                if (opened == S_FALSE) break;  // the phone closed the connection
                if (FAILED(opened)) {
                    result = HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
                    break;
                }
            }
            first = false;
            if (!plain.empty() && !reader.Add(plain.data(), plain.size())) {
                result = HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
                break;
            }
            while (reader.Next(&incoming)) {
                if (incoming.flags & kPhoneControls) {
                    std::vector<PhoneControl> list;
                    if (!ParsePhoneControls(incoming.payload, &list)) continue;  // a broken list is not used
                    std::lock_guard<std::mutex> hold(lock);
                    if (list != controls) {
                        controls.swap(list);
                        ++controlsChange;
                    }
                    continue;
                }
                if (!units.Take(incoming, &unit)) continue;
                if (av_new_packet(packet, static_cast<int>(unit.size())) < 0) continue;
                memcpy(packet->data, unit.data(), unit.size());
                if (incoming.flags & kPhoneKeyFrame) packet->flags |= AV_PKT_FLAG_KEY;
                if (avcodec_send_packet(codec, packet) >= 0) {
                    while (avcodec_receive_frame(codec, frame) >= 0) {
                        if (FitFrameToYuy2(frame, &scaler, kWidth, kHeight, &canvas)) {
                            std::lock_guard<std::mutex> hold(lock);
                            latest = canvas;
                            fresh = true;
                        }
                    }
                }
                av_packet_unref(packet);
            }
            if (reader.Broken()) {
                result = HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
                break;
            }
        }
    }
    sws_freeContext(scaler);
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    return result;
}

void PhoneSource::State::Run() {
    av_log_set_level(AV_LOG_QUIET);
    SOCKET s = INVALID_SOCKET;
    HRESULT result = Connect(&s);
    if (SUCCEEDED(result)) {
        result = Stream(s);
        shutdown(s, SD_BOTH);
        closesocket(s);
    }
    if (result == kTryOlderVersion && !stop) {  // an older phone app: the same again, without camera controls
        version = kPhoneOldVersion;
        s = INVALID_SOCKET;
        result = Connect(&s);
        if (SUCCEEDED(result)) {
            result = Stream(s);
            shutdown(s, SD_BOTH);
            closesocket(s);
        }
    }
    if (!stop) error = FAILED(result) ? result : HRESULT_FROM_WIN32(ERROR_CONNECTION_UNAVAIL);
}

PhoneSource::PhoneSource() = default;
PhoneSource::~PhoneSource() { Close(); }
bool PhoneSource::Supported() { return true; }

HRESULT PhoneSource::Open(const std::string& address, const std::string& code, const std::string& pin) {
    Close();
    std::string host;
    uint16_t port = 0;
    if (!ParsePhoneAddress(address, &host, &port) || !IsPhoneCode(code)) return E_INVALIDARG;
    if (!StartWinsock()) return E_FAIL;
    state_ = std::make_unique<State>();
    state_->host = host;
    state_->port = port;
    state_->code = code;
    state_->pin = pin;
    state_->thread = std::thread(&State::Run, state_.get());
    return S_OK;
}

void PhoneSource::Close() {
    if (state_) {
        state_->stop = true;
        if (state_->thread.joinable()) state_->thread.join();
        SecureZeroMemory(state_->code.data(), state_->code.size());
        state_.reset();
    }
    picture_.clear();
}

std::string PhoneSource::Fingerprint() const {
    if (!state_) return std::string();
    std::lock_guard<std::mutex> hold(state_->lock);
    return state_->fingerprint;
}

std::vector<PhoneControl> PhoneSource::Controls() const {
    if (!state_) return {};
    std::lock_guard<std::mutex> hold(state_->lock);
    return state_->controls;
}

unsigned PhoneSource::ControlsChange() const {
    if (!state_) return 0;
    std::lock_guard<std::mutex> hold(state_->lock);
    return state_->controlsChange;
}

void PhoneSource::SetControl(PhoneControlId id, int32_t value) {
    if (!state_) return;
    std::lock_guard<std::mutex> hold(state_->lock);
    for (PhoneControl& c : state_->controls) {  // shown at once; the phone confirms with its next list
        if (c.id == id && value >= c.minimum && value <= c.maximum && c.value != value) {
            c.value = value;
            ++state_->controlsChange;
        }
    }
    if (state_->pending.size() < 64) state_->pending.emplace_back(id, value);
}

HRESULT PhoneSource::Update(bool* changed) {
    *changed = false;
    if (!state_) return E_UNEXPECTED;
    {
        std::lock_guard<std::mutex> hold(state_->lock);
        if (state_->fresh) {
            picture_.swap(state_->latest);
            state_->fresh = false;
            *changed = true;
        }
    }
    return static_cast<HRESULT>(state_->error.load());
}

}  // namespace tumon

#else  // built without FFmpeg

namespace tumon {

struct PhoneSource::State {};

PhoneSource::PhoneSource() = default;
PhoneSource::~PhoneSource() = default;
bool PhoneSource::Supported() { return false; }
HRESULT PhoneSource::Open(const std::string&, const std::string&, const std::string&) { return E_NOTIMPL; }
std::string PhoneSource::Fingerprint() const { return std::string(); }
std::vector<PhoneControl> PhoneSource::Controls() const { return {}; }
unsigned PhoneSource::ControlsChange() const { return 0; }
void PhoneSource::SetControl(PhoneControlId, int32_t) {}
void PhoneSource::Close() {}
HRESULT PhoneSource::Update(bool* changed) {
    *changed = false;
    return E_NOTIMPL;
}

}  // namespace tumon

#endif
