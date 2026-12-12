#include "rtsp_source.h"

#ifdef TUMON_WITH_RTSP

#include <atomic>
#include <mutex>
#include <thread>

#pragma warning(push)
#pragma warning(disable : 4244 4267 4100)
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/log.h>
#include <libswscale/swscale.h>
}
#pragma warning(pop)

#include "ffmpeg_yuy2.h"
#include "rtsp_url.h"

namespace tumon {

namespace {

constexpr ULONGLONG kSilenceLimitMs = 10000;  // nothing from the camera for this long = give up and reconnect

HRESULT OpenFailure(int averror) {
    switch (ClassifyRtspError(averror)) {
        case RtspFailure::Login: return kRtspLogin;
        case RtspFailure::NotFound: return kRtspNotFound;
        case RtspFailure::Unreachable: return kRtspUnreachable;
        case RtspFailure::Other: break;
    }
    return HRESULT_FROM_WIN32(ERROR_CONNECTION_UNAVAIL);
}

// ClassifyRtspError() knows FFmpeg's numbers without its headers; they must stay the same.
static_assert(AVERROR_HTTP_UNAUTHORIZED == -(0xF8 | ('4' << 8) | ('0' << 16) | ('1' << 24)), "FFmpeg error tags");
static_assert(AVERROR_EXIT == -('E' | ('X' << 8) | ('I' << 16) | ('T' << 24)), "FFmpeg error tags");

}  // namespace

struct RtspSource::State {
    std::string url;
    std::thread thread;
    std::atomic<bool> stop{false};
    std::atomic<ULONGLONG> lastHeard{0};
    std::atomic<long> error{S_OK};  // set once, when the thread gives up

    std::mutex lock;
    std::vector<uint8_t> latest;  // guarded by lock
    bool fresh = false;

    void Run();
    void Publish(const AVFrame* frame, SwsContext** scaler, std::vector<uint8_t>* canvas);
};

namespace {

// FFmpeg asks this while it waits for the network.
int Interrupt(void* opaque) { return static_cast<std::atomic<bool>*>(opaque)->load() ? 1 : 0; }

}  // namespace

void RtspSource::State::Publish(const AVFrame* frame, SwsContext** scaler, std::vector<uint8_t>* canvas) {
    if (!FitFrameToYuy2(frame, scaler, kWidth, kHeight, canvas)) return;
    std::lock_guard<std::mutex> hold(lock);
    latest = *canvas;
    fresh = true;
}

void RtspSource::State::Run() {
    av_log_set_level(AV_LOG_QUIET);  // FFmpeg's messages can contain the address with the password

    // The interrupt callback stops a blocking read when we are asked to stop or the camera has gone quiet.
    std::atomic<bool> abort{false};
    std::atomic<bool> finished{false};
    std::thread watch([&] {
        while (!finished) {
            if (stop || GetTickCount64() - lastHeard > kSilenceLimitMs) abort = true;
            Sleep(50);
        }
    });

    AVFormatContext* format = avformat_alloc_context();
    AVCodecContext* codec = nullptr;
    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    SwsContext* scaler = nullptr;
    std::vector<uint8_t> canvas;
    HRESULT failure = HRESULT_FROM_WIN32(ERROR_CONNECTION_UNAVAIL);

    do {
        if (!format || !packet || !frame) break;
        format->interrupt_callback.callback = Interrupt;
        format->interrupt_callback.opaque = &abort;
        AVDictionary* options = nullptr;
        av_dict_set(&options, "rtsp_transport", "tcp", 0);             // no lost packets, passes more routers
        av_dict_set(&options, "protocol_whitelist", "rtsp,rtp,rtcp,udp,tcp", 0);  // nothing but the network camera
        av_dict_set(&options, "allowed_media_types", "video", 0);
        const int opened = avformat_open_input(&format, url.c_str(), nullptr, &options);
        av_dict_free(&options);
        if (opened < 0) {  // avformat_open_input has freed the context
            failure = OpenFailure(opened);
            break;
        }
        lastHeard = GetTickCount64();
        format->probesize = 1 << 20;
        format->max_analyze_duration = 2 * AV_TIME_BASE;
        if (avformat_find_stream_info(format, nullptr) < 0) break;

        const AVCodec* decoder = nullptr;
        const int stream = av_find_best_stream(format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
        if (stream < 0 || !decoder) break;
        codec = avcodec_alloc_context3(decoder);
        if (!codec || avcodec_parameters_to_context(codec, format->streams[stream]->codecpar) < 0) break;
        codec->flags |= AV_CODEC_FLAG_LOW_DELAY;
        codec->thread_type = FF_THREAD_SLICE;  // frame threads would add delay
        if (avcodec_open2(codec, decoder, nullptr) < 0) break;

        lastHeard = GetTickCount64();
        while (!abort) {
            const int read = av_read_frame(format, packet);
            if (read < 0) break;
            lastHeard = GetTickCount64();
            if (packet->stream_index == stream && avcodec_send_packet(codec, packet) >= 0) {
                while (avcodec_receive_frame(codec, frame) >= 0) Publish(frame, &scaler, &canvas);
            }
            av_packet_unref(packet);
        }
    } while (false);

    sws_freeContext(scaler);
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    if (format) avformat_close_input(&format);
    finished = true;
    watch.join();
    if (!stop) error = failure;
}

RtspSource::RtspSource() = default;
RtspSource::~RtspSource() { Close(); }
bool RtspSource::Supported() { return true; }

HRESULT RtspSource::Open(const std::string& url) {
    Close();
    static const int network = avformat_network_init();
    if (network < 0) return E_FAIL;
    state_ = std::make_unique<State>();
    state_->url = url;
    state_->lastHeard = GetTickCount64();
    state_->thread = std::thread(&State::Run, state_.get());
    return S_OK;
}

void RtspSource::Close() {
    if (state_) {
        state_->stop = true;
        if (state_->thread.joinable()) state_->thread.join();
        SecureZeroMemory(state_->url.data(), state_->url.size());
        state_.reset();
    }
    picture_.clear();
}

HRESULT RtspSource::Update(bool* changed) {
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

struct RtspSource::State {};

RtspSource::RtspSource() = default;
RtspSource::~RtspSource() = default;
bool RtspSource::Supported() { return false; }
HRESULT RtspSource::Open(const std::string&) { return E_NOTIMPL; }
void RtspSource::Close() {}
HRESULT RtspSource::Update(bool* changed) {
    *changed = false;
    return E_NOTIMPL;
}

}  // namespace tumon

#endif
