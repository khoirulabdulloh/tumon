# Roadmap

Status key: **planned**, **in progress**, **done**. Nothing below is done yet. Dates are not promised;
milestones are ordered by risk, riskiest first.

## Milestone 0: find out what TeamTalk accepts (passed 2026-11-23; follow-ups below)

The project rests on what TeamTalk 5 needs to list and start a camera. Working model (from a TeamTalk device-list
screenshot, user reports and the [probe results](docs/research/probe-results-2026-11-23.md)): it **lists** real Windows
cameras but not pure DirectShow filters, and a listed camera must **start** with a format and size it can capture
(probably YUY2, modest resolution). See the [findings](docs/research/teamtalk-iriun-findings.md).

- [x] Device probe tool written and run (`tools/device-probe`).
- [x] TeamTalk's device list captured (lists Surface camera, SplitCam driver, Iriun, Windows Virtual Camera; not OBS or recent SplitCam).
- [x] Recorded TeamTalk's Video Capture preferences and error messages (SplitCam driver: "Custom video format", "Failed to initialize video device").
- [x] TeamTalk's *Video Resolution* list for Iriun captured (8 sizes × FPS 29 and 60: built from Media Foundation types).
- [ ] Capture TeamTalk's *Image Format* dropdown, and the *Video Resolution* and *Image Format* lists for Surface Camera Front; check the TeamTalk SDK header for its supported pixel formats.
- [ ] Record which listed cameras actually start and show video (Surface camera, Iriun, Windows Virtual Camera, SplitCam driver).
- [x] Media Foundation device list from the probe: identical to TeamTalk's list (the four real Windows cameras).
- [ ] Probe OBS Virtual Camera while started; read each camera's native Media Foundation formats (`ActivateObject` still fails in the probe) to see why the Surface camera needs a custom format.
- [x] Read every camera's **native** Media Foundation formats (`tumon_mfinfo`): only Iriun offers YUY2 natively and only Iriun fills TeamTalk's list.
- [x] Test-pattern Media Foundation camera written, built, unit-tested and verified through a source reader (`tumon_selftest`: 12 media types, 30 fps, correct sizes).
- [x] **Test camera registered and tried in TeamTalk 5.23 (2026-11-23): listed, resolution list filled by itself (640x480, 320x240, 1280x720 at FPS 30), YUY2 chosen, video shown. Milestone 0 passed; ADR 0001 accepted.**
- [x] 640x480 and 1280x720 confirmed in TeamTalk (user screenshots); 320x240 still to be confirmed.
- [ ] Capture TeamTalk's *Image Format* dropdown for Tumon Camera (it was hidden behind the resolution list).
- [ ] Check that a second TeamTalk client receives and decodes the video.
- [x] Decision: a *system* camera (`MFVirtualCameraLifetime_System` + `MFVirtualCameraAccess_AllUsers`) so it persists across restarts (TeamTalk saves the camera as its list index). Tool written: `tumon_vcam_ctl install|remove|status`; `install-test-camera.ps1 -Permanent` wires it up.
- [x] Permanent camera installed on the test PC and verified from Windows with no host program running: listed at position 4, 60 of 60 frames at 30 fps (2026-11-23).
- [x] Permanent camera used in TeamTalk after a Windows restart (user report). Caveat: the list order changed across the restart (Tumon 4 to 0) and TeamTalk now saves `deviceid=0`; unclear whether it remapped by itself or was re-selected.
- [ ] Ask/test: after a restart, is Tumon Camera already selected in TeamTalk without choosing it again?
- [ ] (done, kept for the record) Try the permanent camera in TeamTalk: install with `-Permanent`, select it in TeamTalk, close all programs, restart Windows, check `tumon_vcam_ctl status` and that TeamTalk still finds it at the same position.

- [ ] Build a minimal `IMFMediaSource` that outputs a test pattern (based on Microsoft's VCamSample pattern).
- [ ] Register it with `MFCreateVirtualCamera`; confirm it appears in the Windows Camera app.
- [ ] Confirm it appears in TeamTalk's video device list and that the picture is sent to another client.
- [ ] Record the result in the research note and ADR 0001 (confirm or reverse the decision).

## Milestone 1: local cameras (in progress)

- [x] Shared-memory frame channel (`cpp/src/channel`) and a console feeder (`tumon_feeder`) that reads a laptop camera and publishes YUY2: tested in-process with the Surface camera (1280x720 at 30 pictures/s, camera opened only while Tumon Camera is in use). Unit-tested channel and scaler.
- [x] Same in **TeamTalk**: updated DLL installed (administrator, `-Permanent`), `tumon_feeder --device "Surface Camera Front"` running, TeamTalk shows the live moving picture (user, 2026-11-23). Found and fixed on the way: two feeders at once fail (0xC00D3704); a second feeder is now refused.
- [x] **Phone colours, resolved: the phone app swaps red and blue; the laptop receiver is correct (observation 32), so it is not a Tumon fault and Tumon must not "compensate" (that would break every correct receiver).** Optional: confirm with another camera on the same phone, and report it to the TeamTalk developers. Original note: orange looks purple on the TeamTalk phone app (observation 31). Decide with the colour-bar test (stop the feeder; bars are white, yellow, cyan, green, magenta, red, blue from the left) and by comparing the phone's view of another camera (Iriun, or the Surface camera chosen directly). If only Tumon is affected, check the YUV matrix (BT.601 vs BT.709) and range.
- [x] Pacing: with a feeder running the source now follows the camera's rhythm instead of its own clock (0 repeated pictures, 0 time-outs in the in-process test). Needs the DLL re-installed (administrator) to take effect in TeamTalk.
- [ ] **Phone lag** (observation 33): re-test in TeamTalk with the new DLL, at 640x480 and 320x240 (TeamTalk encodes VP8 at 256 kbps by default, which is little for 1280x720), and compare Iriun on the same phone.
- [ ] Check smoothness and delay in TeamTalk over several minutes with one feeder.
- [x] A second TeamTalk client (another PC) sees the video (user report). Still to record: sizes tried, colours, smoothness and delay on the receiver.
- [ ] Try a **USB webcam** (none is connected on the test PC; the Logitech C920 is unplugged).
- [x] A proper app, `Tumon.exe`: camera choice, Start/Stop, tray, start with Windows, English and Bahasa Indonesia, standard controls (MSAA roles and names checked).
- [ ] Try the app with a screen reader (Narrator, NVDA) and a blind TeamTalk user.

### Launch of 0.1.0

- [x] Installer compiled (Inno Setup 6.7.3).
- [x] First install verified on this PC (2026-11-27).
- [x] Upgrade over an installed copy works (2026-11-27); video shows in TeamTalk with the installed app.
- [ ] Check that Tumon opened by the new installer runs as the normal user (not administrator).
- [x] Uninstall tested on this PC (2026-11-28): camera, files, registration, shortcut and uninstall entry removed.
- [ ] Confirm the "open at sign-in" entry is removed by uninstall (tick it first), and that no empty folder stays.
- [x] Release candidate built from the committed code (clean build, 4 of 4 tests, no Visual C++ redistributable needed).
- [x] Release notes drafted (`docs/release-notes/v0.1.0.md`).
- [ ] Test the installer on a second Windows 11 PC that has never had Tumon.
- [ ] Decide about code signing (without it Windows SmartScreen warns).
- [ ] Restrict who may write to the frame channel, or state the limitation in the release notes (SECURITY.md).
- [x] App icon from the Tumon logo (app, tray, installer).
- [x] GitHub release `v0.1.0` as a pre-release (2026-11-28, on the maintainer's instruction), unsigned, limitations
  stated in the notes.
- [ ] Known and accepted for now: the TeamTalk phone app shows red and blue swapped; some lag on phones.
- [ ] Resolution and frame-rate selection.
- [ ] Preview in the app window: built (camera held open only while Start is on, the window is visible and the box is
  ticked) and the live picture shows (user report). Still to check: the camera light goes off when the window is
  hidden or minimized, preview and TeamTalk together, CPU use.
- [ ] Say in text whether anyone is in the picture, for users who cannot see the preview.
- [ ] Screen and window sources: built, checked with a test window; a chosen source shows in the preview and in
  TeamTalk (user reports). Still: check readability, CPU use and screen-reader use of the source list.
- [ ] Effects, stage A (mirror, turn, zoom, colour, name, pause): built, tried with a test camera and reported working
  by the user. Still: screen-reader use, processor use with a real camera. Stage B (needs person segmentation): background blur, virtual background,
  automatic framing, spoken hints about the face's position. Blur, backgrounds and the presentation cut-out are
  released in 0.7.0 (ADR 0006). Spoken hints are built and reported working with a real camera, not yet released;
  still to check: hearing them while TeamTalk has the focus, processor use (ADR 0007). Automatic framing is *planned*.
- [ ] Presentation mode (camera in a corner): built, unit-tested, and reported working with a real camera and in
  TeamTalk. Still: readability of small text, CPU use, mirroring, screen-reader use.
- [ ] RTSP camera source: built with FFmpeg and checked against a local test camera. Still: a real Tapo camera, TeamTalk,
  delay and CPU use, reconnecting after the camera or Wi-Fi drops, H.265, and attaching FFmpeg's source to the release.
- [x] Fallback picture when no source is active: the Tumon artwork with a turning circle (automated tests; seen in
  TeamTalk on the build PC, user report; part of 0.2.0).
- [ ] Installer (Inno Setup): registers and unregisters the camera cleanly; code-signed.
- [ ] Keyboard-only and Narrator-tested interface, English and Bahasa Indonesia.

- [ ] A plain-text "TeamTalk setup" panel stating the exact device, resolution and image format to pick (accessible).

## Milestone 2: effects and control (planned)

- [ ] Flip, rotate, crop, brightness, contrast.
- [ ] Optional background blur (CPU first).
- [ ] `tumonctl` command line and MCP server, mirroring `tapisctl`.

## Milestone 3: phone as a camera (planned)

- [ ] Android app streaming over Wi-Fi, discovery on the local network. Phase 1 written: the *Phone camera* source
  in Tumon (address typed by hand, [protocol](docs/phone-protocol.md)) and the phone app (`android/`, first version);
  not tried together on a real phone yet. Discovery: the phone announces itself (mDNS) and Tumon's *Find phones* lists
  it; not tried on a real network yet.
- [ ] USB connection through adb port forwarding. Written: *Connect over USB* in Tumon's phone camera settings and
  `tumon_feeder --phone-usb` find adb and run `adb forward`; not tried on a real phone yet. Bundling adb with Tumon is
  not planned (it is a large separate download with its own licence terms).
- [ ] Protocol decision recorded as an ADR (H.264 vs MJPEG, latency target, encryption): proposed in
  [ADR 0008](docs/decisions/0008-phone-camera-over-tcp.md), waiting for the maintainer's acceptance.
- [ ] Phone controls (ADR 0008 phase 4), in steps: (1) on the phone: preview while sending, switch cameras without
  reconnecting, mirror the preview, grid, dim the screen (written, not tried on a real phone yet); (2) picture
  controls from Tumon over the protocol: camera, zoom, focus, exposure, white balance, torch (written, protocol
  version 3, not tried on a real phone yet); (3) the phone's
  microphone (planned, needs its own decision).
- [ ] iPhone app (stretch).

## Milestone 4: polish and release (planned)

- [ ] Documentation with screenshots, troubleshooting from real reports.
- [ ] First public release `0.1.0`.

## Out of scope for now

- Windows 10 support (the virtual camera API is Windows 11 only; a DirectShow fallback could be reconsidered
  in a future ADR if demand is clear).
- macOS and Linux.
- Video filters that need a GPU.
