#include "camera_feeder.h"

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdlib>
#include <cwctype>
#include <mutex>

#include "../channel/frame_channel.h"
#include "background.h"
#include "face_finder.h"
#include "phone_source.h"
#include "rtsp_source.h"
#include "screen_capture.h"
#include "segmenter.h"

#pragma comment(lib, "mfplat")
#pragma comment(lib, "mf")
#pragma comment(lib, "mfuuid")
#pragma comment(lib, "mfreadwrite")
#pragma comment(lib, "ole32")

using Microsoft::WRL::ComPtr;

namespace tumon {

namespace {

const DWORD kVideoStream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
constexpr wchar_t kOwnName[] = L"Tumon Camera";

bool ContainsNoCase(const std::wstring& haystack, const std::wstring& needle) {
    auto lower = [](std::wstring s) {
        std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
        return s;
    };
    return lower(haystack).find(lower(needle)) != std::wstring::npos;
}

struct Device {
    std::wstring name;
    ComPtr<IMFActivate> activate;
};

std::vector<Device> EnumerateDevices() {
    std::vector<Device> devices;
    ComPtr<IMFAttributes> attrs;
    if (FAILED(MFCreateAttributes(&attrs, 1))) return devices;
    attrs->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);
    IMFActivate** list = nullptr;
    UINT32 count = 0;
    if (FAILED(MFEnumDeviceSources(attrs.Get(), &list, &count))) return devices;
    for (UINT32 i = 0; i < count; ++i) {
        Device d;
        d.name = L"(unnamed)";
        WCHAR* name = nullptr;
        UINT32 length = 0;
        if (SUCCEEDED(list[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &name, &length)) && name) {
            d.name = name;
            CoTaskMemFree(name);
        }
        d.activate.Attach(list[i]);
        devices.push_back(std::move(d));
    }
    CoTaskMemFree(list);
    return devices;
}

// Steady 30 per second with about 1 ms accuracy, without changing the system timer (Sleep alone is ~15 ms coarse).
class Pacer {
public:
    Pacer() : timer_(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS)) {
        QueryPerformanceFrequency(&frequency_);
    }
    ~Pacer() {
        if (timer_) CloseHandle(timer_);
    }
    Pacer(const Pacer&) = delete;
    Pacer& operator=(const Pacer&) = delete;

    void Wait() {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        const LONGLONG step = frequency_.QuadPart / 30;
        next_ += step;
        if (next_ < now.QuadPart - step || next_ > now.QuadPart + step) next_ = now.QuadPart + step;  // start over
        const LONGLONG ticks = next_ - now.QuadPart;
        if (ticks <= 0) return;
        LARGE_INTEGER due;
        due.QuadPart = -(ticks * 10'000'000 / frequency_.QuadPart);  // relative, in 100 ns units
        if (timer_ && SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE)) {
            WaitForSingleObject(timer_, 100);
        } else {
            Sleep(static_cast<DWORD>(ticks * 1000 / frequency_.QuadPart));
        }
    }

private:
    HANDLE timer_;
    LARGE_INTEGER frequency_{};
    LONGLONG next_ = 0;
};

// An open real camera whose pictures arrive as YUY2.
struct Camera {
    ComPtr<IMFActivate> activate;
    ComPtr<IMFMediaSource> source;
    ComPtr<IMFSourceReader> reader;
    std::wstring name;
    UINT32 width = 0;
    UINT32 height = 0;

    bool IsOpen() const { return reader != nullptr; }
    void Close() {
        reader.Reset();
        if (source) source->Shutdown();
        if (activate) activate->ShutdownObject();
        source.Reset();
        activate.Reset();
    }
};

// Picks the native type closest to what was asked for (never larger than the channel allows).
bool ChooseNativeType(IMFSourceReader* reader, const FeederOptions& want, ComPtr<IMFMediaType>* chosen, UINT32* w, UINT32* h,
                      UINT32* fpsNum, UINT32* fpsDen) {
    long bestScore = -1;
    for (DWORD i = 0;; ++i) {
        ComPtr<IMFMediaType> type;
        const HRESULT hr = reader->GetNativeMediaType(kVideoStream, i, &type);
        if (hr == MF_E_NO_MORE_TYPES || FAILED(hr)) break;

        UINT32 tw = 0, th = 0;
        MFGetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, &tw, &th);
        if (tw == 0 || th == 0 || (tw & 1) || tw > kChannelMaxWidth || th > kChannelMaxHeight) continue;
        UINT32 num = 0, den = 1;
        MFGetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, &num, &den);
        const double fps = den ? static_cast<double>(num) / den : 0.0;

        GUID subtype = GUID_NULL;
        type->GetGUID(MF_MT_SUBTYPE, &subtype);
        long score = std::labs(static_cast<long>(tw) - static_cast<long>(want.width)) +
                     std::labs(static_cast<long>(th) - static_cast<long>(want.height));
        if (fps < want.fps - 1) score += static_cast<long>((want.fps - fps) * 20);  // too slow
        if (fps > 31) score += static_cast<long>(fps - 30);                          // needlessly fast
        if (subtype == MFVideoFormat_MJPG) score += 5;                               // costs a decode

        if (bestScore < 0 || score < bestScore) {
            bestScore = score;
            *chosen = type;
            *w = tw;
            *h = th;
            *fpsNum = num ? num : 30;
            *fpsDen = den ? den : 1;
        }
    }
    return bestScore >= 0;
}

HRESULT OpenCamera(const FeederOptions& options, Camera* camera, bool* missing) {
    *missing = false;
    std::vector<Device> devices = EnumerateDevices();
    Device* chosen = nullptr;
    // Exact name first, then a part of the name. Never Tumon Camera itself: it would feed on its own picture.
    for (Device& d : devices) {
        if (d.name == options.camera && !ContainsNoCase(d.name, kOwnName)) chosen = &d;
    }
    if (!chosen) {
        for (Device& d : devices) {
            if (ContainsNoCase(d.name, options.camera) && !ContainsNoCase(d.name, kOwnName)) {
                chosen = &d;
                break;
            }
        }
    }
    if (!chosen) {
        *missing = true;
        return MF_E_NOT_FOUND;
    }

    ComPtr<IMFMediaSource> source;
    HRESULT hr = chosen->activate->ActivateObject(IID_PPV_ARGS(&source));
    if (FAILED(hr)) return hr;

    // The Video Processor MFT lets Windows convert whatever the camera delivers (NV12, MJPEG...) to YUY2. The basic
    // option (MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING) could not: SetCurrentMediaType failed with 0xC00D5212.
    ComPtr<IMFAttributes> attrs;
    MFCreateAttributes(&attrs, 1);
    attrs->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE);
    ComPtr<IMFSourceReader> reader;
    hr = MFCreateSourceReaderFromMediaSource(source.Get(), attrs.Get(), &reader);

    ComPtr<IMFMediaType> native;
    UINT32 w = 0, h = 0, num = 30, den = 1;
    if (SUCCEEDED(hr) && !ChooseNativeType(reader.Get(), options, &native, &w, &h, &num, &den)) hr = MF_E_INVALIDMEDIATYPE;
    if (SUCCEEDED(hr)) hr = reader->SetCurrentMediaType(kVideoStream, nullptr, native.Get());
    if (SUCCEEDED(hr)) {
        ComPtr<IMFMediaType> out;
        MFCreateMediaType(&out);
        out->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        out->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_YUY2);
        MFSetAttributeSize(out.Get(), MF_MT_FRAME_SIZE, w, h);
        MFSetAttributeRatio(out.Get(), MF_MT_FRAME_RATE, num, den);
        out->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        hr = reader->SetCurrentMediaType(kVideoStream, nullptr, out.Get());
    }
    if (FAILED(hr)) {
        reader.Reset();
        source->Shutdown();
        chosen->activate->ShutdownObject();
        return hr;
    }

    camera->activate = chosen->activate;
    camera->source = source;
    camera->reader = reader;
    camera->name = chosen->name;
    camera->width = w;
    camera->height = h;
    return S_OK;
}

// Reads one picture and hands it to `use` (YUY2: data, width, height, stride).
template <typename Use>
HRESULT ReadPicture(Camera* camera, Use&& use) {
    DWORD flags = 0;
    LONGLONG timestamp = 0;
    ComPtr<IMFSample> sample;
    const HRESULT hr = camera->reader->ReadSample(kVideoStream, 0, nullptr, &flags, &timestamp, &sample);
    if (FAILED(hr)) return hr;
    if (flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM)) return E_FAIL;
    if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
        ComPtr<IMFMediaType> current;
        if (SUCCEEDED(camera->reader->GetCurrentMediaType(kVideoStream, &current))) {
            MFGetAttributeSize(current.Get(), MF_MT_FRAME_SIZE, &camera->width, &camera->height);
        }
    }
    if (!sample) return S_OK;

    ComPtr<IMFMediaBuffer> buffer;
    if (FAILED(sample->ConvertToContiguousBuffer(&buffer))) return S_OK;
    const int w = static_cast<int>(camera->width);
    const int h = static_cast<int>(camera->height);

    ComPtr<IMF2DBuffer> buffer2d;
    if (SUCCEEDED(buffer.As(&buffer2d))) {
        BYTE* scanline0 = nullptr;
        LONG pitch = 0;
        if (SUCCEEDED(buffer2d->Lock2D(&scanline0, &pitch))) {
            if (pitch > 0) use(scanline0, w, h, static_cast<int>(pitch));
            buffer2d->Unlock2D();
        }
    } else {
        BYTE* data = nullptr;
        DWORD length = 0;
        if (SUCCEEDED(buffer->Lock(&data, nullptr, &length))) {
            if (length >= static_cast<DWORD>(w) * h * 2) use(data, w, h, w * 2);
            buffer->Unlock();
        }
    }
    return S_OK;
}

// The folder this program runs from: where the runtime and the model are.
std::wstring ProgramFolder() {
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full(path, n < MAX_PATH ? n : 0);
    const size_t slash = full.find_last_of(L'\\');
    return slash == std::wstring::npos ? std::wstring() : full.substr(0, slash);
}

// The chosen background behind the person, for one camera. Used by the feeder thread only.
class BehindThePerson {
public:
    // Returns the finished picture (stride width * 2). If the person cannot be found, the whole picture is blurred:
    // what the user wanted hidden is never sent as it is.
    const uint8_t* Apply(Segmenter* segmenter, const uint8_t* picture, int width, int height, int stride,
                         const Finishing& finishing) {
        const size_t bytes = static_cast<size_t>(width) * height * 2;
        out_.resize(bytes);
        input_.resize(3 * kMaskWidth * kMaskHeight);
        mask_.resize(kMaskWidth * kMaskHeight);
        if (!tried_) {
            tried_ = true;
            segmenter->Load(ProgramFolder());
        }
        problem_ = !segmenter->Loaded() || !PictureToModel(picture, width, height, stride, input_.data()) ||
                   !segmenter->Run(input_.data(), mask_.data());
        if (problem_) {
            if (!BlurPicture(picture, width, height, stride, nullptr, true, out_.data())) memset(out_.data(), 0, bytes);
            return out_.data();
        }
        SteadyMask(&kept_, mask_.data(), static_cast<int>(mask_.size()));
        const uint8_t* behind = nullptr;
        int behindWidth = width, behindHeight = height;
        if (finishing.backgroundMode == BackgroundMode::Picture && !finishing.background.empty()) {
            behind = finishing.background.data();
            behindWidth = finishing.backgroundWidth;
            behindHeight = finishing.backgroundHeight;
        } else {
            blurred_.resize(bytes);
            BlurPicture(picture, width, height, stride, kept_.data(),
                        finishing.backgroundMode != BackgroundMode::SlightBlur, blurred_.data());
            behind = blurred_.data();
        }
        if (!OverBackground(picture, width, height, stride, kept_.data(), behind, behindWidth, behindHeight, out_.data())) {
            problem_ = true;
            BlurPicture(picture, width, height, stride, nullptr, true, out_.data());
        }
        return out_.data();
    }

    bool Problem() const { return problem_; }
    void Forget() { kept_.clear(); }

    // Which pixels are the person, for drawing only them; null if the person cannot be found.
    const uint8_t* PersonOnly(Segmenter* segmenter, const uint8_t* picture, int width, int height, int stride) {
        input_.resize(3 * kMaskWidth * kMaskHeight);
        mask_.resize(kMaskWidth * kMaskHeight);
        if (!tried_) {
            tried_ = true;
            segmenter->Load(ProgramFolder());
        }
        problem_ = !segmenter->Loaded() || !PictureToModel(picture, width, height, stride, input_.data()) ||
                   !segmenter->Run(input_.data(), mask_.data());
        if (problem_) return nullptr;
        SteadyMask(&kept_, mask_.data(), static_cast<int>(mask_.size()));
        problem_ = !PersonAlpha(picture, width, height, stride, kept_.data(), &alpha_);
        return problem_ ? nullptr : alpha_.data();
    }

private:
    bool tried_ = false;  // one try to load per Start
    bool problem_ = false;
    std::vector<float> input_, mask_, kept_;
    std::vector<uint8_t> blurred_, out_, alpha_;
};

// Presentation mode's small camera. It is read on its own thread, because waiting for its next picture would slow the
// main picture down; the newest picture is kept for drawing.
class InsetCamera {
public:
    ~InsetCamera() { Stop(); }

    bool Running() const { return thread_.joinable(); }
    bool Problem() const { return problem_; }

    void Start(const std::wstring& name) {
        Stop();
        stop_ = false;
        problem_ = false;
        thread_ = std::thread(&InsetCamera::Run, this, name);
    }

    void Stop() {
        stop_ = true;
        if (thread_.joinable()) thread_.join();
        std::lock_guard<std::mutex> hold(lock_);
        picture_.clear();
    }

    // Draws the newest picture, if there is one, with the camera effects and background into `main`.
    void DrawInto(uint8_t* main, int width, int height, Corner corner, InsetSize size, const Finishing& finishing,
                  Segmenter* segmenter, BehindThePerson* behind) {
        int w = 0, h = 0;
        {
            std::lock_guard<std::mutex> hold(lock_);
            if (picture_.empty()) return;
            copy_ = picture_;
            w = width_;
            h = height_;
        }
        const uint8_t* shown = copy_.data();
        if (finishing.effects.Any()) {
            changed_.resize(copy_.size());
            if (ApplyEffects(copy_.data(), w, h, w * 2, finishing.effects, changed_.data())) shown = changed_.data();
        }
        if (finishing.insetCutout) {
            // If the person cannot be found, nothing is drawn: the camera's room is never shown instead.
            if (const uint8_t* alpha = behind->PersonOnly(segmenter, shown, w, h, w * 2)) {
                DrawCutout(main, width, height, width * 2, shown, alpha, w, h, w * 2, corner, size);
            }
            return;
        }
        if (finishing.backgroundMode != BackgroundMode::None) {
            shown = behind->Apply(segmenter, shown, w, h, w * 2, finishing);
        }
        DrawInset(main, width, height, width * 2, shown, w, h, w * 2, corner, size);
    }

private:
    void Run(std::wstring name) {
        if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
            problem_ = true;
            return;
        }
        FeederOptions want;
        want.camera = name;
        want.width = 640;  // it is shown small
        want.height = 480;
        Camera camera;
        while (!stop_) {
            if (!camera.IsOpen()) {
                bool missing = false;
                if (FAILED(OpenCamera(want, &camera, &missing))) {
                    Fail();
                    continue;
                }
            }
            const HRESULT hr = ReadPicture(&camera, [&](const uint8_t* data, int w, int h, int stride) {
                std::lock_guard<std::mutex> hold(lock_);
                picture_.resize(static_cast<size_t>(w) * h * 2);
                for (int y = 0; y < h; ++y) {
                    memcpy(picture_.data() + static_cast<size_t>(y) * w * 2, data + static_cast<size_t>(y) * stride,
                           static_cast<size_t>(w) * 2);
                }
                width_ = w;
                height_ = h;
                problem_ = false;
            });
            if (FAILED(hr)) {
                camera.Close();
                Fail();
            }
        }
        camera.Close();
        CoUninitialize();
    }

    // Never leave an old picture of the person in the corner. Try again in a second.
    void Fail() {
        problem_ = true;
        {
            std::lock_guard<std::mutex> hold(lock_);
            picture_.clear();
        }
        for (int waited = 0; waited < 1000 && !stop_; waited += 50) Sleep(50);
    }

    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> problem_{false};
    std::mutex lock_;
    std::vector<uint8_t> picture_;
    std::vector<uint8_t> changed_;
    std::vector<uint8_t> copy_;
    int width_ = 0;
    int height_ = 0;
};

}  // namespace

std::vector<std::wstring> ListSourceCameras() {
    std::vector<std::wstring> names;
    for (const Device& d : EnumerateDevices()) {
        if (!ContainsNoCase(d.name, kOwnName)) names.push_back(d.name);
    }
    return names;
}

bool IsTumonCameraInstalled() {
    for (const Device& d : EnumerateDevices()) {
        if (ContainsNoCase(d.name, kOwnName)) return true;
    }
    return false;
}

void CameraFeeder::Start(const FeederOptions& options, Callback callback) {
    Stop();
    SetInsetLayout(options.insetCorner, options.insetSize);
    framingAsked_ = false;  // never answer a question from before
    stop_ = false;
    running_ = true;
    thread_ = std::thread(&CameraFeeder::Run, this, options, std::move(callback));
}

void CameraFeeder::Stop() {
    stop_ = true;
    if (thread_.joinable()) thread_.join();
    running_ = false;
}

void CameraFeeder::Run(FeederOptions options, Callback callback) {
    FeederStatus status;
    auto report = [&](FeederState state) {
        status.state = state;
        if (callback) callback(status);
    };

    const bool comStarted = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    const HRESULT mf = MFStartup(MF_VERSION);
    if (!comStarted || FAILED(mf)) {
        status.error = FAILED(mf) ? mf : E_FAIL;
        report(FeederState::CameraProblem);
        if (SUCCEEDED(mf)) MFShutdown();
        if (comStarted) CoUninitialize();
        running_ = false;
        return;
    }

    // Only one feeder per channel: two of them fight over the real camera (each open fails with 0xC00D3704) and write
    // into the same picture slots. The name includes the channel name so tests use their own.
    std::wstring mutexName = L"Local\\TumonFeeder-";
    for (const wchar_t* c = ChannelNameGlobal(); *c; ++c) mutexName += (*c == L'\\') ? L'_' : *c;
    HANDLE singleInstance = CreateMutexW(nullptr, FALSE, mutexName.c_str());
    if (!singleInstance || GetLastError() == ERROR_ALREADY_EXISTS) {
        report(FeederState::AlreadyRunning);
        if (singleInstance) CloseHandle(singleInstance);
        MFShutdown();
        CoUninitialize();
        running_ = false;
        return;
    }

    FrameChannelClient channel;
    Camera camera;
    ScreenCapture capture;  // used instead of the camera for a screen or window
    RtspSource network;     // used for a network camera
    PhoneSource phone;      // used for the phone app
    const bool isPhone = options.kind == SourceKind::Phone;
    // A network camera or the phone: decoded camera pictures that arrive in their own rhythm.
    const bool isNetwork = options.kind == SourceKind::Network || isPhone;
    bool announced = false;  // the network camera delivered its first picture
    // The phone refused the code: trying again would only lock it, so wait until the user starts again.
    HRESULT phoneRefused = S_OK;
    bool networkRefused = false;  // the camera refused the account: asking again with it would only lock it out
    Pacer pacer;
    // Remember who owns the chosen window. Windows reuses window handles, so once it is closed nothing else may be
    // captured in its place.
    DWORD windowProcess = 0;
    const DWORD windowThread = options.kind == SourceKind::Window ? GetWindowThreadProcessId(options.window, &windowProcess) : 0;
    bool windowClosed = false;
    auto windowGone = [&]() {
        if (options.kind != SourceKind::Window) return false;
        DWORD process = 0;
        if (!windowThread || GetWindowThreadProcessId(options.window, &process) != windowThread || process != windowProcess) {
            windowClosed = true;
        }
        return windowClosed;
    };
    const bool isCamera = options.kind == SourceKind::Camera;
    // Presentation mode: only over a screen, window or network picture.
    InsetCamera inset;
    const bool useInset = !isCamera && !options.insetCamera.empty();
    std::vector<uint8_t> composed;
    // Effects, label and cover as last set; copied only when they change.
    Finishing finishing;
    unsigned finishingSeen = 0;
    std::vector<uint8_t> adjusted, labelled;
    Segmenter segmenter;
    BehindThePerson behindMain, behindInset;
    bool backgroundProblemSeen = false;
    unsigned phoneControlsSeen = 0;  // PhoneSource::ControlsChange() last reported
    // Advice about the face's position.
    FaceFinder faceFinder;
    HintTracker hints;
    std::vector<FaceBox> faces;
    ULONGLONG sourceOpenedAt = 0;
    ULONGLONG nextLook = 0;
    int looks = 0;  // tries for the question being answered
    // Looks at a camera picture as others see it, before a background is put behind the person.
    auto lookForFace = [&](const uint8_t* data, int w, int h, int stride) {
        const bool asked = framingAsked_;
        const bool keep = framingHints_;
        if (!keep) hints.Reset();
        if (!asked) looks = 0;
        const ULONGLONG now = GetTickCount64();
        // A camera that was just opened needs a moment to find its brightness.
        if ((!asked && !keep) || !options.onFraming || now - sourceOpenedAt < 1000 || now < nextLook) return;
        nextLook = now + 500;
        FramingReport out;
        out.asked = asked;
        int luma = 0;
        if (faceFinder.Find(data, w, h, stride, &faces, &luma)) {
            const bool mirrored = finishing.effects.mirror != finishing.effects.flip;
            out.framing = JudgeFraming(faces.data(), static_cast<int>(faces.size()), w, h, luma, mirrored);
        } else {
            out.framing.hint = FramingHint::Unavailable;
        }
        if (asked) {
            // One missed picture is not an answer: look a few times before saying there is no face.
            if (out.framing.hint == FramingHint::NoFace && ++looks < 3) {
                nextLook = now + 200;
                return;
            }
            framingAsked_ = false;
            hints.Said(out.framing, now);
            options.onFraming(out);
        } else if (hints.Offer(out.framing, now)) {
            options.onFraming(out);
        }
    };
    // A camera picture with effects and label, sent and shown.
    auto deliverCamera = [&](const uint8_t* data, int w, int h, int stride, bool preview) {
        if (finishing.effects.Any()) {
            adjusted.resize(static_cast<size_t>(w) * h * 2);
            if (ApplyEffects(data, w, h, stride, finishing.effects, adjusted.data())) {
                data = adjusted.data();
                stride = w * 2;
            }
        }
        lookForFace(data, w, h, stride);
        if (finishing.backgroundMode != BackgroundMode::None) {
            data = behindMain.Apply(&segmenter, data, w, h, stride, finishing);
            stride = w * 2;
        }
        if (!finishing.label.empty()) {
            labelled.resize(static_cast<size_t>(w) * h * 2);
            for (int y = 0; y < h; ++y) {
                memcpy(labelled.data() + static_cast<size_t>(y) * w * 2, data + static_cast<size_t>(y) * stride,
                       static_cast<size_t>(w) * 2);
            }
            DrawLabel(labelled.data(), w, h, w * 2, finishing.label.data(), finishing.labelWidth, finishing.labelHeight, false);
            data = labelled.data();
            stride = w * 2;
        }
        if (channel.IsOpen() && channel.Write(data, w, h, stride)) ++status.sent;
        if (preview) options.onPicture(data, w, h, stride);
    };
    auto sourceOpen = [&]() {
        return isCamera ? camera.IsOpen() : isPhone ? phone.IsOpen() : isNetwork ? network.IsOpen() : capture.IsOpen();
    };
    auto closeSource = [&]() {
        inset.Stop();  // the small camera is on only while the main source is
        hints.Reset();  // when the camera comes on again, the position is said again
        status.insetProblem = false;
        camera.Close();
        capture.Close();
        network.Close();
        phone.Close();
        phoneControlsSeen = 0;
        status.phoneControls.clear();
    };
    uint64_t sentAtLastReport = 0;
    ULONGLONG lastReport = GetTickCount64();
    ULONGLONG lastChannelTry = 0;
    FeederState last = FeederState::Stopped;
    auto enter = [&](FeederState state) {
        if (state != last) {
            last = state;
            report(state);
        }
    };

    enter(FeederState::Waiting);
    // Wait in short steps so Stop() returns quickly.
    auto pause = [&](int milliseconds) {
        for (int waited = 0; waited < milliseconds && !stop_; waited += 50) Sleep(50);
    };

    while (!stop_) {
        if (finishingSeen != finishingChange_) {
            std::lock_guard<std::mutex> hold(finishingLock_);
            finishing = finishing_;
            finishingSeen = finishingChange_;
            if (finishing.backgroundMode == BackgroundMode::None && !finishing.insetCutout) {
                behindMain.Forget();
                behindInset.Forget();
                status.backgroundProblem = false;
            }
        }
        if (windowGone()) {  // for good: the app stops sending when it hears this
            closeSource();
            status.error = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
            enter(FeederState::CameraMissing);
            pause(500);
            continue;
        }
        const bool preview = preview_ && options.onPicture;
        const bool wanted = preview || framingAsked_;  // the camera is wanted even if no program uses Tumon Camera
        // The channel exists only once some program has opened Tumon Camera; look for it a few times a second.
        if (!channel.IsOpen() && GetTickCount64() - lastChannelTry >= 250) {
            lastChannelTry = GetTickCount64();
            channel.Open();
        }
        if (!channel.IsOpen() && !wanted) {
            if (sourceOpen()) closeSource();
            status.picturesPerSecond = 0;
            status.consumers = 0;
            enter(FeederState::Waiting);
            pause(250);
            continue;
        }

        status.consumers = channel.Consumers();
        if (!options.always && !wanted && status.consumers <= 0) {
            if (sourceOpen()) closeSource();
            status.picturesPerSecond = 0;
            enter(FeederState::Waiting);
            pause(200);
            continue;
        }

        // Paused: the camera or screen is closed (its light goes off) and the cover is sent in its place.
        if (!finishing.cover.empty()) {
            framingAsked_ = false;
            if (sourceOpen()) closeSource();
            status.picturesPerSecond = 0;
            if (channel.IsOpen() &&
                channel.Write(finishing.cover.data(), finishing.coverWidth, finishing.coverHeight, finishing.coverWidth * 2)) {
                ++status.sent;
            }
            if (preview) {
                options.onPicture(finishing.cover.data(), finishing.coverWidth, finishing.coverHeight, finishing.coverWidth * 2);
            }
            enter(FeederState::Covered);
            pacer.Wait();
            continue;
        }

        if (!sourceOpen()) {
            bool missing = false;
            HRESULT hr = S_OK;
            if (isCamera) {
                hr = OpenCamera(options, &camera, &missing);
            } else if (isPhone) {
                hr = FAILED(phoneRefused) ? phoneRefused : phone.Open(options.url, options.phoneCode, options.phonePin);
                announced = false;
            } else if (isNetwork) {
                hr = networkRefused ? kRtspLogin : network.Open(options.url);
                announced = false;
            } else {
                const HWND target = options.kind == SourceKind::Window ? options.window : nullptr;
                missing = windowGone();
                hr = missing ? MF_E_NOT_FOUND : capture.Open(options.monitor, target);
            }
            if (FAILED(hr)) {
                framingAsked_ = false;  // the status says what is wrong
                status.error = hr;
                enter(missing ? FeederState::CameraMissing : FeederState::CameraProblem);
                pause(1000);
                continue;
            }
            sourceOpenedAt = GetTickCount64();
            status.camera = isCamera ? camera.name : options.camera;
            status.width = isCamera ? camera.width : ScreenCapture::kWidth;
            status.height = isCamera ? camera.height : ScreenCapture::kHeight;
            status.error = S_OK;
            status.minimized = false;
            sentAtLastReport = status.sent;
            lastReport = GetTickCount64();
            if (!isNetwork) enter(FeederState::Streaming);  // a network camera: once its first picture is here
        }

        HRESULT hr = S_OK;
        if (isCamera) {
            hr = ReadPicture(&camera, [&](const uint8_t* data, int w, int h, int stride) {
                deliverCamera(data, w, h, stride, preview);
            });
        } else {
            // A screen gives a picture only when something changes, and a network camera has its own rhythm, so send
            // the latest one at a steady 30 per second; otherwise Tumon Camera would think the feeder had stopped.
            bool changed = false;
            hr = isPhone ? phone.Update(&changed) : isNetwork ? network.Update(&changed) : capture.Update(&changed);
            const std::vector<uint8_t>& picture = isPhone ? phone.Picture() : isNetwork ? network.Picture() : capture.Picture();
            if (isPhone && SUCCEEDED(hr)) {
                std::vector<std::pair<PhoneControlId, int32_t>> changes;
                {
                    std::lock_guard<std::mutex> hold(phoneLock_);
                    changes.swap(phoneChanges_);
                }
                for (const auto& change : changes) phone.SetControl(change.first, change.second);
                if (phone.ControlsChange() != phoneControlsSeen) {
                    phoneControlsSeen = phone.ControlsChange();
                    status.phoneControls = phone.Controls();
                    if (announced) report(FeederState::Streaming);
                }
            }
            if (useInset && SUCCEEDED(hr) && !inset.Running()) inset.Start(options.insetCamera);
            if (isNetwork && SUCCEEDED(hr) && !picture.empty() && !announced) {
                announced = true;
                if (isPhone) status.phoneFingerprint = phone.Fingerprint();
                enter(FeederState::Streaming);
            }
            if (SUCCEEDED(hr) && !picture.empty()) {
                constexpr int w = ScreenCapture::kWidth, h = ScreenCapture::kHeight;
                static_assert(RtspSource::kWidth == w && RtspSource::kHeight == h && PhoneSource::kWidth == w &&
                                  PhoneSource::kHeight == h,
                              "every decoded source gives pictures of the screen size");
                if (isNetwork && !useInset) {
                    deliverCamera(picture.data(), w, h, w * 2, preview);
                } else {
                    const uint8_t* out = picture.data();
                    if (isNetwork && finishing.effects.Any()) {  // a network camera is a camera too
                        adjusted.resize(picture.size());
                        if (ApplyEffects(out, w, h, w * 2, finishing.effects, adjusted.data())) out = adjusted.data();
                    }
                    if (isNetwork) lookForFace(out, w, h, w * 2);
                    if (isNetwork && finishing.backgroundMode != BackgroundMode::None) {
                        out = behindMain.Apply(&segmenter, out, w, h, w * 2, finishing);
                    }
                    if (useInset || !finishing.label.empty()) {
                        composed.assign(out, out + picture.size());  // the source keeps its picture for the next round
                        if (useInset) {
                            inset.DrawInto(composed.data(), w, h, static_cast<Corner>(insetCorner_.load()),
                                           static_cast<InsetSize>(insetSize_.load()), finishing, &segmenter, &behindInset);
                        }
                        if (!finishing.label.empty()) {  // not on top of the small camera
                            const bool right = useInset && static_cast<Corner>(insetCorner_.load()) == Corner::BottomLeft;
                            DrawLabel(composed.data(), w, h, w * 2, finishing.label.data(), finishing.labelWidth,
                                      finishing.labelHeight, right);
                        }
                        out = composed.data();
                    }
                    if (channel.IsOpen() && channel.Write(out, w, h, w * 2)) ++status.sent;
                    if (preview) options.onPicture(out, w, h, w * 2);
                }
            }
            if (useInset && SUCCEEDED(hr) && inset.Problem() != status.insetProblem) {
                status.insetProblem = !status.insetProblem;
                if (!isNetwork || announced) report(FeederState::Streaming);
            }
            pacer.Wait();
            if (SUCCEEDED(hr) && capture.Minimized() != status.minimized) {
                status.minimized = !status.minimized;
                report(FeederState::Streaming);
            }
        }
        if (FAILED(hr)) {
            framingAsked_ = false;
            closeSource();
            if (isPhone && (hr == kPhoneWrongCode || hr == kPhoneLocked || hr == kPhoneCertChanged)) phoneRefused = hr;
            if (isNetwork && !isPhone && hr == kRtspLogin) networkRefused = true;
            status.error = hr;
            enter(windowGone() ? FeederState::CameraMissing : FeederState::CameraProblem);
            pause(500);
            continue;
        }
        if (isCamera) {
            status.width = camera.width;
            status.height = camera.height;
        }
        const bool backgroundProblem = (finishing.backgroundMode != BackgroundMode::None || finishing.insetCutout) &&
                                       (behindMain.Problem() || behindInset.Problem());
        if (backgroundProblem != backgroundProblemSeen) {
            backgroundProblemSeen = backgroundProblem;
            status.backgroundProblem = backgroundProblem;
            if (!isNetwork || announced) report(FeederState::Streaming);
        }

        const ULONGLONG now = GetTickCount64();
        // Never report "streaming" for a network camera that has not delivered a picture yet.
        if (now - lastReport >= 2000 && (!isNetwork || announced)) {
            status.picturesPerSecond =
                static_cast<double>(status.sent - sentAtLastReport) * 1000.0 / static_cast<double>(now - lastReport);
            sentAtLastReport = status.sent;
            lastReport = now;
            report(FeederState::Streaming);
        }
    }

    closeSource();
    report(FeederState::Stopped);
    CloseHandle(singleInstance);
    MFShutdown();
    CoUninitialize();
    running_ = false;
}

}  // namespace tumon
