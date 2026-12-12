// The engine that reads a video source (a real camera, a screen or a window) and feeds Tumon Camera through the
// frame channel. Used by the app
// (tumon.exe) and by the console tool (tumon_feeder.exe).
//
// It runs on its own thread. The real camera is opened only while some program is using Tumon Camera, or while the
// caller asks for a preview, so the camera's light is on only then. Only one feeder per channel can run at a time.
#pragma once

#include <windows.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "effects.h"
#include "framing.h"
#include "phone_protocol.h"
#include "pip.h"

namespace tumon {

// Names of the cameras that can be used as a source (every Media Foundation camera except Tumon Camera itself).
// The calling thread must have COM and Media Foundation started.
std::vector<std::wstring> ListSourceCameras();

// True if Windows lists a camera called "Tumon Camera" (the virtual camera is installed).
bool IsTumonCameraInstalled();

// Phone: the Tumon phone app (phone_source.h, ADR 0008). Network and Phone are both decoded camera pictures.
enum class SourceKind { Camera, Screen, Window, Network, Phone };

// Advice about where the person's face is, for camera, network-camera and phone sources (docs/decisions/0007).
struct FramingReport {
    Framing framing;
    bool asked = false;  // the answer to CheckFraming(), not a change noticed by itself
};

struct FeederOptions {
    SourceKind kind = SourceKind::Camera;
    HMONITOR monitor = nullptr;  // for SourceKind::Screen (see screen_capture.h)
    HWND window = nullptr;       // for SourceKind::Window
    std::string url;             // for SourceKind::Network: RTSP address, may hold the password (never logged)
                                 // for SourceKind::Phone: the phone's address as typed ("host" or "host:port")
    std::string phoneCode;       // for SourceKind::Phone: the six digits shown on the phone (never logged)
    std::string phonePin;        // for SourceKind::Phone: the remembered certificate fingerprint, empty to pair
    // Camera: its name, or part of it, as returned by ListSourceCameras(). Otherwise: a name to show.
    std::wstring camera;
    UINT32 width = 1280;
    UINT32 height = 720;
    UINT32 fps = 30;
    bool always = false;  // keep the real camera open even when nobody uses Tumon Camera
    // Presentation mode, for a screen, window or network source: this camera's picture (name as from
    // ListSourceCameras()) is drawn into a corner. Empty for none. It is open only while the main source is.
    std::wstring insetCamera;
    Corner insetCorner = Corner::BottomRight;
    InsetSize insetSize = InsetSize::Medium;
    // For a preview: called on the feeder thread with each YUY2 picture while SetPreview(true). It must return
    // quickly and must not wait for the thread that calls Stop().
    std::function<void(const uint8_t* yuy2, int width, int height, int stride)> onPicture;
    // Called on the feeder thread with advice about the face's position. The same rules as onPicture.
    std::function<void(const FramingReport&)> onFraming;
};

enum class FeederState {
    Stopped,
    Waiting,         // armed: no program is using Tumon Camera, so the real camera is closed
    Streaming,       // the real camera is open and pictures are being sent
    CameraProblem,   // the camera could not be opened or stopped; it will be tried again
    CameraMissing,   // no camera matches the chosen name; it will be looked for again
    AlreadyRunning,  // another feeder holds this channel; this one has ended
    Covered,         // video is paused: the cover picture is sent and the source is closed
};

struct FeederStatus {
    FeederState state = FeederState::Stopped;
    std::wstring camera;  // the real camera's full name once opened
    UINT32 width = 0;
    UINT32 height = 0;
    double picturesPerSecond = 0;
    long consumers = 0;
    HRESULT error = S_OK;
    uint64_t sent = 0;
    bool minimized = false;  // the captured window is minimized: the picture does not change
    bool insetProblem = false;  // presentation mode: the small camera cannot be used, only the main picture is sent
    // A background effect is chosen but the person cannot be found: the whole camera picture is blurred instead.
    bool backgroundProblem = false;
    // Phone camera: the phone's certificate fingerprint once it accepted the code; to remember when pairing.
    std::string phoneFingerprint;
    // Phone camera: the phone's camera controls (empty with an older phone app, or before they arrive).
    std::vector<PhoneControl> phoneControls;
};

// What is put behind the person in camera pictures. Picture: Finishing::background (a colour is a picture too).
enum class BackgroundMode { None, SlightBlur, StrongBlur, Picture };

// What is done to the pictures before they are sent. May be changed while sending.
struct Finishing {
    Effects effects;  // for camera pictures (the main camera, a network camera, the small camera), not for screens
    BackgroundMode backgroundMode = BackgroundMode::None;  // camera pictures, including the small one
    bool insetCutout = false;  // presentation mode: only the person from the small camera, without its box
    std::vector<uint8_t> background;                       // YUY2, for BackgroundMode::Picture
    int backgroundWidth = 0;
    int backgroundHeight = 0;
    std::vector<uint8_t> label;  // a name drawn at the bottom of every picture: coverage values, or empty
    int labelWidth = 0;
    int labelHeight = 0;
    // While not empty, video is paused: this YUY2 picture is sent instead and no camera or screen is opened.
    std::vector<uint8_t> cover;
    int coverWidth = 0;
    int coverHeight = 0;
};

class CameraFeeder {
public:
    // Called on the feeder thread whenever the state changes, and about every two seconds while streaming.
    using Callback = std::function<void(const FeederStatus&)>;

    CameraFeeder() = default;
    ~CameraFeeder() { Stop(); }
    CameraFeeder(const CameraFeeder&) = delete;
    CameraFeeder& operator=(const CameraFeeder&) = delete;

    void Start(const FeederOptions& options, Callback callback);
    void Stop();  // waits for the thread to end
    bool Running() const { return running_; }
    // Effects, label and cover, from now on (also for a later Start).
    void SetFinishing(const Finishing& finishing) {
        std::lock_guard<std::mutex> hold(finishingLock_);
        finishing_ = finishing;
        ++finishingChange_;
    }
    // While true, the real camera stays open (even with no program using Tumon Camera) and onPicture is called.
    void SetPreview(bool wanted) { preview_ = wanted; }
    // Answers once through onFraming. The camera is opened for it if need be, and closed again.
    void CheckFraming() { framingAsked_ = true; }
    // While true, changes of the face's position are reported, whenever the camera is open for another reason.
    void SetFramingHints(bool wanted) { framingHints_ = wanted; }
    // Phone camera: asks the phone to change one of its camera controls (FeederStatus::phoneControls).
    void SetPhoneControl(PhoneControlId id, int32_t value) {
        std::lock_guard<std::mutex> hold(phoneLock_);
        if (phoneChanges_.size() < 64) phoneChanges_.emplace_back(id, value);
    }
    // Moves or resizes the small picture while sending.
    void SetInsetLayout(Corner corner, InsetSize size) {
        insetCorner_ = static_cast<int>(corner);
        insetSize_ = static_cast<int>(size);
    }

private:
    void Run(FeederOptions options, Callback callback);

    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> preview_{false};
    std::atomic<bool> framingAsked_{false};
    std::atomic<bool> framingHints_{false};
    std::atomic<int> insetCorner_{static_cast<int>(Corner::BottomRight)};
    std::atomic<int> insetSize_{static_cast<int>(InsetSize::Medium)};
    std::mutex phoneLock_;
    std::vector<std::pair<PhoneControlId, int32_t>> phoneChanges_;
    std::mutex finishingLock_;
    Finishing finishing_;
    std::atomic<unsigned> finishingChange_{1};
};

}  // namespace tumon
