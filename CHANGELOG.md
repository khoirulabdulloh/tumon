# Changelog

All notable changes to Tumon are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/). Downloads and full release notes will be on the
[releases page](https://github.com/khoirulabdulloh/tumon/releases).

## [Unreleased]

## [0.10.0] - 2026-12-12

Phone camera controls: a preview and screen choices on the phone, and the phone's camera controlled from Tumon.
Installer: `Tumon-Setup-0.10.0.exe` (not code-signed); phone app `tumon-phone-0.10.0-test.apk` (test build). See
[the release notes](docs/release-notes/v0.10.0.md).

### Added
- **Phone app: preview and screen choices** (ADR 0008 phase 4, first step). While a laptop is connected the phone
  shows a preview of the camera and keeps the screen on while the app is open. Choosing the other camera now
  switches at once instead of at the next connection. New choices under *This phone's screen*: mirror the preview
  (the phone's screen only), a rule-of-thirds grid, and dimming the screen while sending. The privacy note now says
  the video is encrypted (TLS, since 0.9.0). Built and checked in CI only; not yet tried on a real phone.
- **Phone camera controls from Tumon** (phone protocol version 3). While the phone app is sending, Tumon's *Video* tab
  shows *Phone camera*: back or front camera, zoom, light (torch), automatic focus or focus by hand, exposure and
  white balance, as far as the phone's camera has them. Changes reach the phone at once and the phone's own choices
  show in Tumon. Tumon still works with the phone app of 0.9.x (it falls back to version 2, without controls), and
  the new phone app still works with Tumon 0.9.x. Checked with unit tests and the test phone in CI; not yet tried
  with a real phone.

### Changed
- The phone camera settings no longer say that the video is unencrypted (it is encrypted with TLS since 0.9.0).

### Verified
- CI builds 0.10.0 on Windows (all 18 CTest tests, among them the new phone controls and older-phone-app checks) and
  builds the phone app with its unit tests. The workflows built `Tumon-Setup-0.10.0.exe` (SHA-256
  `c30b2ce4211bf0e59caf55be301a493c8e3e49c49b2dbf1dba0db8c33e383f7d`) and `tumon-phone-0.10.0-test.apk` (SHA-256
  `7cc29fbf84f2ca5253fa3e337073925e46fef5a9364d29fc1fd87fcd42855a3a`) on GitHub and attached them, with Qt's source
  and the three FFmpeg source attachments, to the draft release.
- `v0.10.0` published as a normal GitHub release (2026-12-13, on the maintainer's instruction), tag on `83d70f0`, the
  merge commit of the release pull request. All six asset digests were checked before publishing, and GitHub's
  "latest release" names `v0.10.0`. The maintainer had not reported a test of this installer or APK before
  publishing; the phone features have not been tried with a real phone.

## [0.9.1] - 2026-12-12

Several network cameras saved by name, and clearer network camera errors. Installer: `Tumon-Setup-0.9.1.exe`
(not code-signed). See [the release notes](docs/release-notes/v0.9.1.md).

### Added
- **Saved network cameras.** Network camera settings keep several cameras by name (*Save as new*, *Delete*, and a
  *Saved cameras* list that fills in the address, user name and password). Each saved camera is its own entry in the
  *Video source* list (*Network camera: name*), so switching cameras is one choice. Passwords stay encrypted with
  Windows data protection. The single network camera of 0.9.0 and earlier becomes the first saved camera, named after
  its host, with its password; the chosen camera is still written where earlier versions look, so going back loses
  nothing. Tested with unit tests and the local test server, not yet with a real camera.
- **Clearer network camera problems.** The status now says whether the camera refused the user name or password, has
  no video at that address (RTSP 404), or cannot be reached (host not found, refused, no answer). After a refused
  account Tumon no longer asks again every half second, which could lock the camera account; it tries again after a
  settings change or Stop and Start.
- Workflow *Phone APK for a release*: run by hand with a tag, it builds the phone app and attaches
  `tumon-phone-X.Y.Z-test.apk` to that tag's draft release (made from the release notes if missing). It never
  publishes and never changes a published release. See [releasing](docs/releasing.md#phone-app-apk).
- Workflow *Windows installer for a release*: run by hand with a tag, it builds `Tumon-Setup-X.Y.Z.exe` on GitHub from
  the commit the draft release points at and attaches it, with the Qt and FFmpeg source archives, to that draft. It
  never publishes. See [releasing](docs/releasing.md#windows-installer-on-github).

### Verified
- CI builds 0.9.1 on Windows and runs all CTest tests. The workflow *Windows installer for a release* built
  `Tumon-Setup-0.9.1.exe` (SHA-256 `9c734ecdee4b466e0a07b6b3f135736804b90dc434ea30a48d8f3a76ecae2886`) on GitHub
  and attached it, with Qt's source and the three FFmpeg source attachments, to the draft release.
- The maintainer installed that installer and reported that it works well (2026-12-12).
- `v0.9.1` published as a normal GitHub release (2026-12-12, on the maintainer's instruction), tag on `275af6e`, the
  merge commit of the release pull request. The published installer is the same file the maintainer tested; all five
  asset digests are unchanged after publishing, and GitHub's "latest release" names `v0.9.1`. No phone APK is attached
  (the phone app did not change; 0.9.0's APK still applies).

## [0.9.0] - 2026-12-09

Your Android phone as a camera, over Wi-Fi or USB (test build of the phone app). Installer: `Tumon-Setup-0.9.0.exe`
(not code-signed). See [the release notes](docs/release-notes/v0.9.0.md).

### Added
- **Phone camera over USB** (ADR 0008 phase 2, part 3; not yet tried with a real phone): *Connect over USB* in the
  phone camera settings finds Android's `adb` (PATH or the Android SDK folder), runs `adb forward tcp:47810
  tcp:47810` and fills in `127.0.0.1`; the outcome (no adb, no phone, phone has not allowed this PC, several phones)
  is said in words. Also `tumon_feeder --phone-usb`. Needs USB debugging on the phone; adb is not bundled.
- **Encrypted phone connection with pairing** (ADR 0008 phase 2, part 2; not yet tried with a real phone): protocol
  version 2 runs inside TLS. The phone app makes an EC key once in the Android Keystore with a self-signed
  certificate; Tumon (Schannel, `tls_client.*`) remembers its SHA-256 fingerprint after the first right code and
  checks it before sending the code on later connections. A changed certificate stops the connection with its own
  message and is never retried; *Forget the paired phone* in the phone camera dialog pairs again. Version 1 is no
  longer accepted. `tools/phone_test_server.py` uses TLS too (certificate made with `openssl`), and the
  `phone_source` test runs against a Schannel TLS pretend phone, including a changed certificate.
- **Find phones** (ADR 0008 phase 2, part 1; not yet tried with a real phone): the phone app announces itself on the
  local network (DNS-SD over mDNS, `_tumon-camera._tcp`, named after the phone model) while Start is on, and
  *Phone camera settings...* in Tumon has a *Find phones* button that lists the phones heard; choosing one fills in
  the address, and the result is said by the screen reader. Also `tumon_feeder --find-phones`.
- **Tumon phone app for Android, first version** (`android/`, ADR 0008 phase 1; built and unit-tested in CI, not yet
  tried on a real phone, not released): Start/Stop, the phone's address and a six-digit pairing code (three wrong
  codes lock it for 30 seconds), front or back camera, hardware H.264 at 1280x720, 30 per second, low latency; the
  camera is on only while a laptop that gave the code is connected. Kotlin with the Android framework only. Built for
  TalkBack (spoken names, headings, live status, code read digit by digit, vibrations), English and Bahasa Indonesia.
  CI job `android` builds the debug APK, runs the unit tests and lint, and keeps the APK as an artifact.
- **Phone camera, laptop side** (ADR 0008, phase 1; for the phone app above, not yet tried together with a real
  phone): a *Phone camera (Tumon app)* source with *Phone camera settings...* for the phone's address and its
  six-digit code (stored encrypted, like the network camera password). `PhoneSource` connects over TCP, checks the
  code and decodes H.264 with the FFmpeg already used for network cameras (the fitting code is now shared in
  `ffmpeg_yuy2.*`). Effects, background, position hints and presentation mode work as for a network camera. A wrong
  code is not tried again, so the phone is never locked. Protocol in `docs/phone-protocol.md` (encrypted, see above).
  `tumon_feeder --phone HOST[:PORT]` with `TUMON_PHONE_CODE`, and `tools/phone_test_server.py` as a pretend phone.
  New CTest tests `phone_protocol` and `phone_source` (the second against a pretend phone on 127.0.0.1). Not tried
  on a real PC by hand yet; CI builds and runs the tests.

### Changed
- Proposed [ADR 0008](docs/decisions/0008-phone-camera-over-tcp.md) for the phone camera: a Kotlin Android app
  sending H.264 over TCP, the same path for Wi-Fi and USB (built in this version, see *Added*).
- Added a monthly Dependabot config for GitHub Actions; repository security settings (secret scanning, private vulnerability reporting, release tag protection) were switched on.

### Verified
- CI builds 0.9.0 on Windows and runs all CTest tests, and builds the phone app with its unit tests and lint. The
  0.9.0 installer has **not yet been built or installed** on the build PC, and the phone camera has **not yet been
  tried with a real phone**; both are to do before publishing.
- `v0.8.0` published as a normal GitHub release (2026-12-09, on the maintainer's instruction), tag on the merge
  commit of the release pull request, with the installer, Qt's source and the three FFmpeg source attachments; all
  five asset digests equal the local files, and GitHub's "latest release" names `v0.8.0`. The attached installer is
  the file that was installed on the build PC.

## [0.8.0] - 2026-12-09

Spoken position hints and the new repository address. Installer: `Tumon-Setup-0.8.0.exe` (not code-signed). See
[the release notes](docs/release-notes/v0.8.0.md).

### Added
- **Position hints** (the maintainer reported that they work well with a real camera; not yet checked while TeamTalk
  has the focus): *Check my position* on the *Video* tab says where to move so
  that your face is well placed, and *Keep telling me* says it when it changes. Spoken by your screen reader and
  shown as text, using the face detector in Windows. See
  [ADR 0007](docs/decisions/0007-spoken-framing-hints.md).

### Changed
- The repository moved to the maintainer's own account, `khoirulabdulloh/tumon`. Links in the documents, the issue
  templates, the installer and the program (the *About* page and the update notice) now use the new address. Older
  versions still reach it, because GitHub forwards the old address.
- `main` is now protected by a ruleset (the CI checks `windows` and `repo-structure` must pass before a pull
  request is merged; no force pushes, no deletion). Merged branches are deleted automatically.

### Verified
- The 0.8.0 build has no warnings, all 15 tests pass, and the installer `Tumon-Setup-0.8.0.exe` compiles.
- The 0.8.0 installer was installed over 0.7.1 on the build PC (the 22 compared program files match the build);
  the maintainer reported that it works well. The clean-PC check is still to do.
- `v0.7.1` published as a normal GitHub release (2026-11-30, on the maintainer's instruction), tag on the merge
  commit, with the installer, Qt's source and the three FFmpeg source attachments; all five asset digests equal the
  local files, and GitHub's "latest release" names `v0.7.1`.

## [0.7.1] - 2026-11-30

Screen-reader fixes. Installer: `Tumon-Setup-0.7.1.exe` (not code-signed). See
[the release notes](docs/release-notes/v0.7.1.md).

### Fixed
- Screen readers are now told when sending stops because the source changed or the shared window closed, and when
  another Tumon program is already sending. These messages were shown but not announced.
- The theme choices are named with their group ("Theme: Light"), and the zoom slider with its unit.

### Added
- [A screen-reader test walk](docs/testing-screen-readers.md).

### Verified
- The 0.7.1 installer was installed over 0.7.0 on the build PC (the 22 compared program files match the build); the
  maintainer reported that it works well.
- The maintainer tried the build with Narrator and reported that it works well (not the full walk; no NVDA or JAWS).
- `v0.7.0` published as a normal GitHub release (2026-11-29, on the maintainer's instruction), tag on the merge
  commit, with the installer, Qt's source and the three FFmpeg source attachments; all five asset digests equal the
  local files, and GitHub's "latest release" names `v0.7.0`.

## [0.7.0] - 2026-11-29

Background effects. Installer: `Tumon-Setup-0.7.0.exe` (not code-signed). See
[the release notes](docs/release-notes/v0.7.0.md).

### Added
- **Backgrounds** (*Effects* tab): slight or strong blur, a plain colour, or your own picture behind you, for camera
  and network pictures and the small camera of presentation mode. The person is found on the PC by MediaPipe Selfie
  Segmentation run with ONNX Runtime 1.32.0 (telemetry off), loaded only when used. If the person cannot be found,
  the **whole picture is blurred** instead of being sent as it is. New tests `background` and `segmenter`;
  `packaging/ai/get-ai.ps1` fetches the runtime and model. The installer grows by about 5 MB.
  Checked on one PC with the local test camera: colour, picture, missing picture and blur show in the preview, and
  in over 40 s with blur running the app's only TCP connection was to that test camera on 127.0.0.1 (no UDP).
  The picture work was checked on a sample photo. Tried by the user with a real camera: it works, but the edge around the person was not neat enough; the mask is
  therefore now fitted to the edges in the picture (a guided filter on its brightness and colour), which on two
  sample photos removes the jagged rim. About 15 ms per 1280x720 picture on the build PC, plus the model. The user then reported the edge as neat.
- **Remove my background** (*Presentation* tab): only the person from the small camera is drawn over the
  presentation, without a box or frame, standing on the lower edge in the bottom corners. If the person cannot be
  found, the camera is left out, never shown with its room. Checked on sample photos over a drawn slide; the user
  then reported it good.

### Verified
- The 0.7.0 installer was installed on the build PC (the 26 compared program files match the build, including the
  runtime and the model); the user reported that it works well. The network check was made earlier with a build
  copy, not with the installed one.
- `v0.6.0` published as a normal GitHub release (2026-11-29, on the maintainer's instruction), tag on the merge
  commit, with the installer, Qt's source and the three FFmpeg source attachments; all five asset digests equal the
  local files, and GitHub's "latest release" (what the update notice reads) names `v0.6.0`.

## [0.6.0] - 2026-11-29

Effects, a Pause button and update notices. Installer: `Tumon-Setup-0.6.0.exe` (not code-signed). See
[the release notes](docs/release-notes/v0.6.0.md).

### Added
- **Effects** tab: mirror, flip, turn by 90, 180 or 270 degrees, zoom and move, brightness, contrast, warmth and
  *Brighten dark rooms* for camera and network pictures (and the small camera of presentation mode); a name drawn on
  the video. Changes apply while sending. Background blur and virtual backgrounds are **not** included yet.
- **Pause video** (status bar and tray menu): others see a still picture, and the camera or screen is closed until
  *Resume video*. New test `effects` (it also prints the time per picture: about 4 ms for 1280x720 on the build PC).
  Tried with the local test camera; the user then reported that it works well.
- **Update notice** (*Settings › Updates*, off by default): when Tumon opens it asks GitHub for the newest release and,
  if it is newer, offers *Download* (opens the release page), *Skip this version* or *Later*. *Check now* does the same
  on demand. Nothing is downloaded or installed by itself; pre-releases are not offered. Uses Windows' own HTTPS
  (WinHTTP). New test `version_compare`.

### Verified
- The 0.6.0 installer was installed on the build PC (the 21 compared program files match the build); the user
  reported that it works well.
- `v0.5.1` published as a normal GitHub release (2026-11-29, on the maintainer's instruction), tag on the merge
  commit, with the installer, Qt's source and the three FFmpeg source attachments; all five asset digests equal the
  local files.

## [0.5.1] - 2026-11-29

Keyboard and large-text fixes. Installer: `Tumon-Setup-0.5.1.exe` (not code-signed). See
[the release notes](docs/release-notes/v0.5.1.md).

### Fixed
- Keyboard: each group of choices (corner, size, theme) is one Tab stop on the chosen one, and the arrow keys choose.
  Before, Tab landed on the first choice and the arrows moved without choosing.
- A dotted outline shows keyboard focus on readable text (status, Guide steps, notes); only a text cursor did.
- Alt shortcuts that were used twice on one page are unique again, in both languages (new test `mnemonics`).
- The app follows the Windows *Text size* setting up to 225 %, which Qt does not do by itself; the window grows or
  scrolls to fit.
- The focus outline is easier to see in the dark theme.

### Changed
- README header in the style of Tapis: the logo with a transparent background is the heading, with a white wordmark on
  dark pages. `tools/make_logo.py` makes both pictures.
- A 1280 x 640 social preview card (`assets/logo/social-preview.png`), made by the same script, to upload under the
  repository's *Settings > Social preview*.

### Verified
- The 0.5.1 installer was installed on the build PC (the 21 compared program files match the build); the user
  reported that it works well. Screen readers, high contrast and the real Windows text size setting were not
  reported as tried.
- `v0.5.0` published as a normal GitHub release (2026-11-29, on the maintainer's instruction), tag on the merge
  commit, with the installer, Qt's source and the three FFmpeg source attachments; all five asset digests equal the
  local files.

## [0.5.0] - 2026-11-29

Presentation mode. Installer: `Tumon-Setup-0.5.0.exe` (not code-signed). See
[the release notes](docs/release-notes/v0.5.0.md).

### Added
- **Presentation mode** (new *Presentation* tab): while sending a screen, a window or a network camera, your camera can
  be drawn into a corner, as meeting programs show a presenter. Choose the camera, one of four corners and one of three
  sizes; the corner and size can be changed while sending. The small camera is read on its own thread and is on only
  while the main source is; if it cannot be used, only the main picture is sent and the status says so.
  `tumon_feeder` has `--inset NAME`. New unit test `pip` (places, frame, averaging). The user reported that the camera
  shows correctly in the corner.

### Verified
- The 0.5.0 installer was installed over 0.4.0 on the build PC (the 21 compared program files match the build); the
  user reported that it works well, including in TeamTalk. Processor use was not measured.
- `v0.4.0` published as a normal GitHub release (2026-11-29, on the maintainer's instruction), tag on the merge commit,
  with the installer, Qt's source and the three FFmpeg source attachments; all five asset digests equal the local files.
- The published installer is the file installed on the build PC (the 21 compared program files match the build). Before
  the last change the user reported that it works, including in TeamTalk; after it, that the focus outline behaves
  correctly. Not done before publishing: a screen reader, high contrast, a PC that never had Tumon, uninstalling 0.4.0.

## [0.4.0] - 2026-11-29

Released as a normal release on the maintainer's instruction; the installer is not code-signed. Known limitations are in
[the release notes](docs/release-notes/v0.4.0.md).

### Changed
- **The app is now built with Qt Widgets** (C++), replacing the plain Win32 window
  ([ADR 0005](docs/decisions/0005-qt-widgets-app.md)). Same functions, new look: header, tabs **Video**, **Guide**,
  **Settings** and **About**, a source card, a wide preview that shows the camera's idle artwork while nothing is sent,
  and a status card with a dot and a word for the state. The window can be resized and maximized.
- **Theme:** *Light* (default), *Dark* or *System*. With Windows high contrast the app's colours are dropped.
- The TeamTalk instructions are on the *Guide* tab. In the source card the network camera's button is greyed out unless
  that camera is chosen. *Exit* is on *Settings*; the tray menu can choose the source and open *Settings*.
- **Keyboard:** Ctrl+Tab and Ctrl+Shift+Tab change the tab, F5 reloads the sources, Esc hides the window. The focus
  outline on tabs and buttons appears when reached with the keyboard, not after a mouse click.
- The preview releases the camera while another tab than *Video* is open.
- Qt (LGPL v3) and the Visual C++ runtime now ship with the app, with Qt's licence texts and its list of third-party
  parts.
- Checked on one PC: the seven tests; on each tab UI Automation lists the controls with names; recording ten tab changes
  maximized shows no half-drawn frame; Start, preview, leaving and returning to the *Video* tab, and Stop work with the
  local test camera `tools/rtsp_test_server.py`. **Not yet checked: a real camera, screen or window in this app,
  TeamTalk, the tray menu, a screen reader, high contrast, 200% text size, and a clean build in CI.**

### Verified
- `v0.3.0` published as a GitHub pre-release (2026-11-29, on the maintainer's instruction), tag on the merge commit,
  with the installer and the three FFmpeg source attachments; all four asset digests equal the local files. The
  published installer is the same file that was installed on the build PC. Not done before publishing: installing on a
  PC that never had Tumon, and uninstalling 0.3.0.

## [0.3.0] - 2026-11-29

Preview (pre-release, installer not code-signed). Known limitations are in
[the release notes](docs/release-notes/v0.3.0.md).

### Added
- **Network (RTSP) cameras**, such as an IP or CCTV camera, with FFmpeg 9.1 built as LGPL DLLs
  ([ADR 0004](docs/decisions/0004-rtsp-with-ffmpeg.md)). A *Network camera settings* dialog takes the address, user name
  and password (stored encrypted); `tumon_feeder --rtsp` does the same from a console. Tested only against the local
  test camera `tools/rtsp_test_server.py` (right password, wrong password, nothing listening). **Not yet tested with a
  real camera or in TeamTalk.** First picture after about 3 seconds in that test.
- CI builds FFmpeg from the pinned recipe (cached) and passes on GitHub with it. It first moves the runner's vcpkg to
  the pinned baseline, and `screen_capture.cpp` silences the newer compiler's experimental-coroutine error.
- **Share a screen or a window.** The source list now offers cameras, screens and open windows (a browser, a
  presentation), captured with Windows.Graphics.Capture and sent as Tumon Camera at 1280x720
  ([ADR 0003](docs/decisions/0003-screen-and-window-sources.md)). A screen or window is shared only after pressing
  *Start*; switching to or from one stops sending; closing the shared window stops sending; window titles are not saved.
  `tumon_feeder` has `--screen N` and `--window TITLE`. Checked with the new `bgra_fit` unit test and with
  `tumon_capture_test`, which captures a window it creates itself (correct colours, about 30 pictures per second,
  a closed window reported). In the app, run from a build folder, the chosen window or screen shows in the preview (user-reported). Later seen in
  TeamTalk (see *Verified*); how readable it is there was not reported.
- **Preview in the app window.** After *Start*, `Tumon.exe` shows what the camera sees, next to the controls, even
  before any program uses Tumon Camera. A *Show preview* check box (on by default) turns it off. The camera is held open
  for the preview only while the window is visible; hiding or minimizing it releases the camera unless another program
  is using Tumon Camera. The status text says when the camera is on only for the preview. English and Bahasa Indonesia.
  Built and tests pass. The live picture shows in the preview with the build run from the build folder on the build
  PC (user-reported). Not yet reported: the camera light going off when the window is minimized, and the preview
  while TeamTalk uses the camera.
- Known gap: a screen-reader user is told that the preview is on, but not what is in the picture (for example whether
  anyone is in frame), which [docs/accessibility.md](docs/accessibility.md) asks for.

### Verified
- A clean 0.3.0 build on the build PC: the seven CTest tests, `tumon_rtsp_test` against the local test camera (right
  password, wrong password, nothing listening) and `tumon_capture_test` pass; the installer compiles; the FFmpeg DLLs
  report LGPL 2.1 or later.
- The 0.3.0 installer was installed on the build PC: one uninstall entry "Tumon version 0.3.0", and the installed
  program files and DLLs match the build. The user reports that it works well (which sources were tried was not
  reported).
- With that installation a shared screen or window shows in TeamTalk (user-reported; which of the two, and how
  readable text is, were not reported).
- `v0.2.0` published as a GitHub pre-release (2026-11-28, on the maintainer's instruction), tag on the merge commit,
  asset digest equal to the local installer.
- A 0.2.0 build made before the merge (same source) was installed over the previous install on the build PC: one
  uninstall entry "Tumon version 0.2.0", Tumon Camera present, works in TeamTalk (user-reported). **The published
  installer file itself, built afterwards from `main`, had not been installed anywhere when it was published.**

## [0.2.0] - 2026-11-28

Preview (pre-release, installer not code-signed). Known limitations are in
[the release notes](docs/release-notes/v0.2.0.md).

### Changed
- README rewritten in the layout of the sister project Tapis, with a screenshot of the app and of the camera picture;
  the 0.1.0 release notes shortened to the same style, and the repository's About text, link and topics filled in.
- With no source running, Tumon Camera now shows the Tumon logo artwork with a turning circle instead of colour bars.
  A 4:3 size crops the artwork a little at the sides, without black bars. Colour bars remain only as the fallback if
  the artwork cannot be loaded. Checked by automated tests and by looking at a rendered frame.

### Verified
- The published `v0.1.0` installer, downloaded from GitHub (hash matches the release), installed on the build PC: one
  uninstall entry "Tumon version 0.1.0", program files from the release build, Tumon Camera present. The downloaded
  file carried no "mark of the web" when checked, so whether SmartScreen would warn is not established.
- With that installation the video shows in TeamTalk (user-reported).
- An installer built from `main` after the merge, installed over 0.1.0 on the same PC (installed camera DLL matches
  the build): TeamTalk shows the logo picture with the turning circle (user-reported). The return to the logo after
  pressing Stop was not reported.

## [0.1.0] - 2026-11-28

First public preview (pre-release, installer not code-signed). Tumon Camera is listed by TeamTalk 5.23, fills its
resolution list by itself and shows a laptop camera's picture; the `Tumon.exe` app, the installer (Windows 11) and CI
are included. Known limitations are in [the release notes](docs/release-notes/v0.1.0.md). The entries below record how
it was built, including findings that were later corrected.

### Added
- Project scaffold: `README.md`, `CLAUDE.md`, `AGENTS.md`, `CHANGELOG.md`, `ROADMAP.md`,
  `CONTRIBUTING.md`, `SECURITY.md`, `PRIVACY.md`, `THIRD_PARTY_NOTICES.md`, `CODE_OF_CONDUCT.md`,
  `LICENSE` (MIT) and `.gitignore`.
- `.github/` issue forms (bug report, feature request), pull-request template and a placeholder CI
  workflow that checks the required project files exist; layout mirrors the Tapis repository.
- `docs/decisions/` (ADR index and template) and `docs/releasing.md`.
- `docs/` with an index, architecture overview, build notes, accessibility requirements and
  troubleshooting guide (all describing the *planned* design; no code exists yet).
- Research note `docs/research/teamtalk-iriun-findings.md` (2026-11-23) comparing how Iriun Webcam, OBS
  Virtual Camera and SplitCam register on Windows 11 and how TeamTalk 5.23 enumerates cameras.
- ADR 0001: use a Media Foundation virtual camera (not a DirectShow filter), which makes Windows 11 the
  minimum supported version.

- `tools/device-probe`: read-only C# tool (builds with the Windows-built-in compiler, no SDK) that lists DirectShow
  and Media Foundation video devices with every format and size they offer. First run recorded in
  `docs/research/probe-results-2026-11-23.md`.

- **`cpp/`: Milestone 0 test camera (C++17, CMake).** `tumon_source.dll` is a Media Foundation media source (activation
  object, `IMFMediaSourceEx`, one stream) offering 12 test media types (YUY2, NV12, RGB32, I420 at 640x480, 320x240,
  1280x720, 30 fps) with a CPU-drawn moving test picture. Plain COM, static C runtime, system DLLs only. Also
  `tumon_vcam_host.exe` (registers the camera with `MFCreateVirtualCamera` while it runs), `tumon_selftest.exe`
  (loads the DLL without registration and verifies all 12 types through a source reader: 20/20 frames, correct byte
  sizes, moving picture, 33.3 ms pacing: all pass), `tumon_mfinfo.exe` (native Media Foundation formats of every
  camera) and unit tests for the picture generator (CTest: 2 of 2 pass). Not yet registered or tried in TeamTalk.
- `tools/test-camera`: `install-test-camera.ps1` / `uninstall-test-camera.ps1` (administrator; copy the DLL to
  `C:\Program Files\Tumon` and register it in HKLM, and exactly reverse that) and a step-by-step README.
- Findings from `tumon_mfinfo` (observation 22): only Iriun offers YUY2 natively (16 YUY2 + 16 RGB24 types);
  the Surface camera and the Windows Virtual Camera offer only NV12; the SplitCam driver only RGB24. TeamTalk's list
  for Iriun has 16 entries, so it uses the YUY2 types only. Tumon will offer native YUY2 and convert NV12 from real
  cameras. `docs/building.md` now describes the real toolchain and build.

- **Milestone 1, first step: a real camera feeds Tumon Camera.**
  - `cpp/src/channel/frame_channel.*`: a shared-memory frame channel (`Global\TumonCameraFrames-v1`, private name
    override `TUMON_CHANNEL_NAME` for tests). Header plus three YUY2 slots (up to 1920x1080), sequence numbers
    instead of locks (a torn read is detected and skipped), a producer time-out of one second, and a count of running
    streams. The source creates it with an access list for the system, administrators, the service account and
    interactively logged-on users only; every field the feeder writes is validated before it is read.
  - The source now shows live pictures when a feeder is publishing (`yuy2_scaler`: fitted into the requested size
    with black bars, converted to every offered format) and the test pattern otherwise.
  - `tumon_feeder.exe --list | --device NAME | --index N`: reads a real camera through Media Foundation, converts
    to YUY2 with the Video Processor MFT, publishes into the channel. It opens the real camera **only while some
    program uses Tumon Camera** (the camera's light is off otherwise), reconnects, and refuses to read Tumon Camera itself.
  - Tests: unit tests for the scaler and the channel (CTest now 4 of 4), and an in-process live test in
    `tumon_selftest` with a fake feeder (picture content, letterboxing, stream count, fall back to the pattern after
    the feeder stops). `tumon_selftest --live N` shows what the source delivers while a separate feeder runs.
  - Run with the Surface camera (no administrator rights, private channel): 1280x720 at 30.0 pictures/s, the source
    switched to live pictures, the real camera closed when the reader stopped (research observation 28).
  - Needs the updated DLL installed by an administrator to appear in TeamTalk; not yet tried there.
- `cpp/tools/vcam_ctl.cpp` (`tumon_vcam_ctl.exe install | remove | status`): registers "Tumon Camera" as a permanent
  camera with `MFVirtualCameraLifetime_System` and `MFVirtualCameraAccess_AllUsers` (administrator), per Microsoft's
  documented behaviour that the same parameters reopen the same camera and `Remove` deletes it. `install-test-camera.ps1`
  gains `-Permanent`; `uninstall-test-camera.ps1` removes a permanent camera first. Built; `status` and the
  non-administrator refusal checked; the permanent install itself not yet run (needs the user's administrator shell).

### Added (release preparation)
- Draft release notes for 0.1.0 (`docs/release-notes/v0.1.0.md`, English with a Bahasa Indonesia summary and known
  limitations). Release candidate built from commit `062bbeb` in a clean folder: 4 of 4 tests pass, the programs need
  no Visual C++ redistributable. Published as a pre-release with this version.

### Added (logo)
- The Tumon logo (`assets/logo/tumon-logo.png`) is now used: a rounded dark blue tile with a T and a camera shape
  (chosen over a first, framed-camera design because it stays readable at 16 to 24 pixels). The tile, without the word,
  with a transparent background, is the icon of `Tumon.exe` (window, taskbar, Alt+Tab, Start menu), its notification-area icon and the
  installer (`cpp/app/tumon.ico`, 16 to 256 pixels). The README shows the full logo. `tools/make_icon.py` (Pillow)
  rebuilds the icon from the logo. Checked: the built programs contain the icon; preview on light and dark backgrounds.

### Verified (uninstall)
- Uninstalling Tumon 0.1.0 on the build PC removed the camera (Windows no longer lists it), the camera registration,
  all program files, the Start menu shortcut and the uninstall entry; no "open at sign-in" entry remained. Per-user
  settings stay on purpose. Whether "open at sign-in" had been ticked before the test is not confirmed.

### Fixed (uninstall)
- An empty `C:\Program Files\Tumon` folder stayed behind, because it already existed from the earlier test install and
  Setup only removes folders it created. The installer now removes it if empty (recompiled; this fix not yet re-tested).

### Added (CI)
- `.github/workflows/ci.yml` now has a **Windows job**: configure and build all native targets (camera DLL, app, tools,
  tests) and run the three unit tests. The media-source self-test runs too but is informational for now, because server
  images may lack parts of Media Foundation. CI does not cover camera registration, the app window, real cameras or
  TeamTalk. The first run on GitHub (commit `f360a8a`) succeeded in both jobs, with no error annotation from the
  self-test step. The self-test is therefore **required** now (all four CTest tests in one step), and the workflow
  uses `actions/checkout@v5` (Node 24), which removes the Node 20 deprecation warning.

### Added (the app)
- **`Tumon.exe`, the first app** (native Win32, version 0.1.0, [ADR 0002](docs/decisions/0002-native-win32-app.md)):
  choose a camera, Start or Stop, status text announced to screen readers, "start sending when Tumon opens", "open
  Tumon when I sign in to Windows", a TeamTalk setup box, English and Bahasa Indonesia (or follow Windows),
  notification-area icon, one instance only, `--tray` to start hidden. Settings are stored per user.
- `cpp/src/feeder/camera_feeder.*`: the feeder engine, now shared by the app and `tumon_feeder.exe` (which became a
  thin console wrapper; `--list` no longer lists Tumon Camera itself).
- `packaging/windows/installer.iss`: Inno Setup script (Program Files, camera registration, permanent camera, Start
  menu, clean uninstall). Compiled with Inno Setup 6.7.3 into `Tumon-Setup-0.1.0.exe` (about 2.1 MB,
  not code-signed; one understood warning about HKCU under an elevated install). **Not yet run.**
- Checked: MSAA reports every control with the right role and name (combo boxes, buttons, check boxes, edit fields);
  with the installed camera, Start gave "Ready", another program reading Tumon Camera gave "Sending Surface Camera
  Front at 1280x720, about 32 pictures per second", leaving gave "Ready" again, then Stop and Exit worked. A second
  start only raises the first window. CTest 4 of 4. Not yet tried by a screen-reader user.

### Verified (installer)
- First run of `Tumon-Setup-0.1.0.exe` on the build PC: `Tumon.exe`, the camera DLL and `tumon_vcam_ctl.exe` identical to
  the build, DLL registered from `C:\Program Files\Tumon`, Tumon Camera present, uninstall entry "Tumon version 0.1.0",
  Start menu shortcut.
- **Video shows in TeamTalk** with the installed version (user-reported).
- **Upgrade over the installed copy:** the newer setup was run (uninstall record updated after it was built); still one
  uninstall entry, installed files identical to the build, Tumon Camera present. Uninstall not yet tested.

### Fixed (installer)
- The app opened **as administrator** after installing (Setup had been started from an administrator shell). The "Open
  Tumon" step now starts it through Explorer, so it runs as the normal user.

### Changed (pacing)
- **Live pictures are no longer sampled on the source's own clock.** With a feeder publishing, each frame request now
  waits for the next new picture (never faster than a quarter above the stream's rate, at most 100 ms) and stamps it with
  its arrival time, so pictures are neither repeated nor dropped for lack of alignment. In-process measurement with the
  Surface camera: 240 requests, 0 repeated pictures, 0 time-outs, average wait 32 ms, fill 2 ms, 29 to 30 different
  pictures per second (before: roughly a third repeated, approximate count). Triggered by a user report of some lag on
  a phone client (observation 33); the phone's lag may also come from size, bitrate or the phone itself.
- Pacing sleeps use a high-resolution waitable timer (about 1.5 ms accuracy here) instead of `Sleep`, which rounded to
  about 11 ms.
- The stream writes diagnostic counters (requests, average wait and fill time, repeated pictures, time-outs) to the
  trace file when `TUMON_TRACE_FILE` is set; nothing is written otherwise. `tumon_selftest --live` stops the stream so
  they appear.
- Needs the DLL re-installed by an administrator to take effect in TeamTalk.

### Tests
- `test_frame_generator` now checks the **colour encoding** itself: pure red and pure blue as exact YUY2 values
  (Y/U/V), the U-then-V order in NV12 and the B-G-R order in RGB32, so a swapped U/V or red/blue channel would be caught.
  Added after a phone client showed orange as purple (research observation 31; cause not yet known).

### Verified
- **A second TeamTalk client on another PC sees the video** from Tumon Camera (user-reported; research observation 30).
  Sizes, colours, smoothness and delay on the receiver are not yet recorded.
- **The live laptop camera appears in TeamTalk through Tumon Camera** (user-reported, with the permanent camera updated
  to the new DLL and `tumon_feeder` running): the Surface camera's picture shows and moves (research observation 29).
- **Permanent system camera works in TeamTalk 5.23 after a Windows restart** (user-reported): the camera's video was
  shown, no host program running. **Correction found later:** Windows' camera list order changed across the restart
  (Tumon from position 4 to 0) and TeamTalk now saves `deviceid=0`, so saved positions are fragile and it is not
  established that TeamTalk remapped by itself (research observations 26 and 27).

### Fixed
- `tumon_feeder.exe` now allows **only one running instance per channel** (a named mutex; the second one prints a
  message and exits with code 65). Two feeders at once fought over the real camera (every open failed with
  `0xC00D3704`) and wrote into the same slots. Found when the user had started two by accident. Verified: a second
  feeder is refused while the first keeps sending about 30 pictures per second.
- `install-test-camera.ps1` could not be run twice: copying over the installed DLL failed ("being used by another
  process") because the Frame Server holds it while the camera exists. It now skips the copy when the DLL is
  identical (hash check) and otherwise stops the Frame Server briefly, copies, and starts it again.
- `uninstall-test-camera.ps1` failed to delete the DLL ("access denied") because the Windows Frame Server keeps it
  loaded after the camera is unregistered. It now stops `FrameServer` and `FrameServerMonitor` briefly, deletes the
  DLL and starts them again. Found when the user ran the first uninstall.

### Changed
- **Milestone 0 passed.** In TeamTalk 5.23 the test camera is listed ("Tumon Camera"), fills *Video Resolution* by itself
  (640x480, 320x240, 1280x720 at FPS 30) and shows the test picture at 640x480 and at 1280x720 (user-confirmed);
  TeamTalk saved YUY2 (`fourcc=101`). ADR 0001 is now Accepted. New finding: TeamTalk stores the camera by its list
  position (`deviceid`), so cameras that come and go shift it; the plan adds a system-lifetime camera and a
  plain-text "TeamTalk setup" helper. README status updated.
- Probe fixed: the Media Foundation device list now works (wrong attribute key GUID replaced by the one found inside
  `TeamTalk5.dll`). It returns exactly the four cameras TeamTalk lists and not OBS or the recent SplitCam virtual
  camera, so TeamTalk's list is Media Foundation's video-capture enumeration. Reading native formats still fails.
- Research note: recorded TeamTalk's saved video settings (1280x720, 24 fps, YUY2, matching the Surface camera's only
  720p mode) and the report that the Surface camera needed a hand-typed custom format. Goal sharpened: Tumon must
  never require a custom format. Probe: still no Media Foundation listing (fails inside the assistant session even
  under a single-threaded apartment); now runs as STA and prints a diagnostic to stderr.
- Research note: recorded TeamTalk's resolution list for Iriun (8 sizes at FPS 29 and 60). The 60 fps entries do not
  exist in the DirectShow view of Iriun, so TeamTalk builds its list through Media Foundation; size does not filter
  cameras out (4K is listed), format does.
- Findings after TeamTalk's Video Capture preferences and error messages: TeamTalk builds its resolution list from
  formats it supports and falls back to "Custom video format" otherwise, where manual entry fails easily; starting
  needs a valid saved combination. Design now aims to make that list fill in by itself, and adds a plain-text
  "TeamTalk setup" helper to the roadmap. Next evidence requested: TeamTalk's Resolution and Image Format
  dropdowns for Surface Camera Front and Iriun.
- Findings after the TeamTalk device-list screenshot and the report that SplitCam's entry is listed but will not
  start: the RGB24 hypothesis is refuted for *listing* (Surface camera and Windows Virtual Camera are listed
  without it). New two-stage working model: TeamTalk lists real Windows cameras (not pure DirectShow filters), and a
  listed camera must also start with a format it can capture (probably YUY2). ADR 0001 is supported again but still
  *Proposed*; README, CLAUDE.md, roadmap and architecture updated to match.
- Findings after the probe (partly superseded by the entry above): devices reported to work all offer RGB24, devices reported to fail do not; OBS Virtual
  Camera offers no formats while stopped. ADR 0001 marked unproven; architecture and roadmap now plan for RGB24 and
  YUY2 and a Milestone 0 build that tests RGB24-only versus YUY2-only.
- Research note: added the user report that OBS becomes visible in TeamTalk through NDI, and marked it as
  unresolved evidence against a pure Media Foundation explanation.

- Research note: added the user report that older SplitCam versions worked in TeamTalk and recent ones do not,
  plus SplitCam's installed components; listed the competing explanations and the device-probe test.

- Research note and README: added the report that many recent laptop cameras are not listed in TeamTalk or fail
  to open; Tumon is now framed as a compatibility adapter (any camera in, TeamTalk-friendly format out), and a
  control test with the Surface camera was added.

- Research note and architecture: recorded the report that TeamTalk uses YUY2, the format names found in
  `TeamTalk5.dll` (with the caveat that they do not prove camera-path support), and a "YUY2 first, modest
  resolution" working assumption.

[Unreleased]: https://github.com/khoirulabdulloh/tumon/compare/v0.10.0...HEAD
[0.10.0]: https://github.com/khoirulabdulloh/tumon/compare/v0.9.1...v0.10.0
[0.9.1]: https://github.com/khoirulabdulloh/tumon/compare/v0.9.0...v0.9.1
[0.9.0]: https://github.com/khoirulabdulloh/tumon/compare/v0.8.0...v0.9.0
[0.8.0]: https://github.com/khoirulabdulloh/tumon/compare/v0.7.1...v0.8.0
[0.7.1]: https://github.com/khoirulabdulloh/tumon/compare/v0.7.0...v0.7.1
[0.7.0]: https://github.com/khoirulabdulloh/tumon/compare/v0.6.0...v0.7.0
[0.6.0]: https://github.com/khoirulabdulloh/tumon/compare/v0.5.1...v0.6.0
[0.5.1]: https://github.com/khoirulabdulloh/tumon/compare/v0.5.0...v0.5.1
[0.5.0]: https://github.com/khoirulabdulloh/tumon/compare/v0.4.0...v0.5.0
[0.4.0]: https://github.com/khoirulabdulloh/tumon/compare/v0.3.0...v0.4.0
[0.3.0]: https://github.com/khoirulabdulloh/tumon/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/khoirulabdulloh/tumon/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/khoirulabdulloh/tumon/releases/tag/v0.1.0
