# CLAUDE.md

Instructions for Claude and other AI agents working in this repository are in [AGENTS.md](AGENTS.md).
Read it first, then [CHANGELOG.md](CHANGELOG.md) for what changed recently and
[docs/research/teamtalk-iriun-findings.md](docs/research/teamtalk-iriun-findings.md) for why the design is what it is.

Key facts that are easy to miss:

- **The app is called Tumon.** It is a Windows virtual camera by SkillsHUB Electronics, sister project of
  [Tapis](https://github.com/khoirulabdulloh/tapis) (microphone noise filter). Repository:
  `khoirulabdulloh/tumon`. Default branch: `main`.
- **The goal is that TeamTalk 5 lists and opens the camera** (and also fixes laptop cameras TeamTalk cannot open).
  What TeamTalk needs is **not fully known**. Working model (2026-11-23, from a TeamTalk device-list screenshot,
  user reports and the [device probe](docs/research/probe-results-2026-11-23.md)), in two stages:
  1. **Listing:** TeamTalk lists real Windows cameras (kernel driver, PnP, Media Foundation) such as Iriun and the
     Windows Virtual Camera, and does **not** list pure DirectShow filters (OBS Virtual Camera, recent SplitCam).
  2. **Starting:** a listed camera can still fail to start (the RGB24-only SplitCam Video Driver does). Probably
     TeamTalk needs a format and size it can capture, likely YUY2 at a modest resolution.
  RGB24 was an earlier hypothesis and is refuted for listing. See [ADR 0001](docs/decisions/0001-media-foundation-virtual-camera.md)
  (Media Foundation virtual camera, **Accepted**).
  **Refinement from native-format data (observation 22):** TeamTalk fills its Video Resolution list only from a
  camera's native **YUY2** types. Iriun is the only camera here offering YUY2 natively (32 native types: 16 YUY2 +
  16 RGB24 → 16 list entries). The Surface camera and the Windows Virtual Camera offer only NV12, the SplitCam driver
  only RGB24, so those fall back to "Custom video format". Tumon therefore offers native YUY2 and converts NV12
  from real cameras to YUY2.
- **Native code exists now** (`cpp/`, Milestone 0 test camera): a Media Foundation media source DLL with 12 test
  media types, a host that registers it, a self-test that verifies it without installing anything, and
  `tumon_mfinfo` for native formats. It builds with VS 2022 Build Tools and CMake, **outside OneDrive**. Registering it
  changes the system (HKLM key + `C:\Program Files\Tumon`): only with the user's say-so, always with the uninstall
  script. **Tested in TeamTalk 5.23 (2026-11-23): listed, resolution list filled by itself (3 entries), YUY2 chosen, video shown** (research observations 23 and 24; ADR 0001 accepted). TeamTalk saves the camera as its **list position** (`deviceid`), so cameras appearing or disappearing shift it. **Permanent system camera verified (2026-11-23):** installed with `install-test-camera.ps1 -Permanent` (`tumon_vcam_ctl`), it works with no program running; TeamTalk showed it after a Windows restart, but the list order changed across the restart (Tumon 4 to 0), so a saved position is fragile (observations 26 and 27). **Live pictures work in-process (observation 28):** `tumon_feeder` reads a real camera, converts to YUY2 and feeds the source through a shared-memory channel (`cpp/src/channel`); the real camera is opened only while Tumon Camera is in use. **In TeamTalk the live Surface picture shows and moves (user-confirmed, observation 29).** Run exactly one feeder: a second one is refused (two fight over the camera, 0xC00D3704). **A second TeamTalk client on another PC also sees the video** (user-reported, observation 30). Tumon has been installed and uninstalled on the author's PC several times; check what is installed before assuming anything.
- **Verify constants and GUIDs against authoritative sources, never memory.** A GUID typed from memory broke the
  first probe; the right one was read from `TeamTalk5.dll`.
- **Milestone 0 passed, but all evidence is from one PC** (Windows 11 build 26300, TeamTalk 5.23, four other cameras).
  Re-check on other PCs and cameras; the [roadmap](ROADMAP.md) lists the follow-ups. Update the research note and
  ADR when new evidence changes the model.
- **Windows 11 only** (build 22000+): `MFCreateVirtualCamera` (ADR 0001) does not exist on Windows 10.
- **Stack:** everything is C++17 + CMake. The app is Qt Widgets (`cpp/app`, [ADR 0005](docs/decisions/0005-qt-widgets-app.md);
  the user moved to Qt after trying a prototype, replacing the Win32 app of 0.1.0 to 0.3.0; get Qt with
  `packaging/qt/get-qt.ps1`), the feeder engine is `cpp/src/feeder` (shared with the
  console tool), the installer is Inno Setup (`packaging/windows/installer.iss`; compiled; install, upgrade and uninstall
  verified on the author's PC, unsigned). **v0.1.0 to v0.3.0 are GitHub pre-releases; v0.4.0, v0.5.0, v0.5.1, v0.6.0, v0.7.0, v0.7.1, v0.8.0, v0.9.0, v0.9.1 and v0.10.0 are normal releases** (2026-11-28
  to 2026-12-13, each with the maintainer's explicit approval; every later release needs their approval again). The published 0.9.1
  installer was built by the *Windows installer for a release* workflow and is the file the maintainer installed and tested
  (0.10.0's installer and APK were built the same way and published before the maintainer reported a test); releases must attach the source of Qt and FFmpeg
  ([releasing](docs/releasing.md)). CI
  (`.github/workflows/ci.yml`) builds on Windows (Qt and FFmpeg included) and runs the CTest tests (seventeen with `TUMON_AI_DIR`, among them `phone_protocol`, `phone_source`, `pip`, `mnemonics`, `effects`, `framing`, `face_finder`, `background` and `segmenter`). Built: camera source DLL, tools, app,
  installer. The app has a preview: it holds the camera
  open only while Start is on, the window is visible, its *Video* tab is open (from 0.4.0) and *Show preview* is ticked.
  The window (maintainer's sketch): header, tab row (Video, Presentation, Effects, Guide, Settings, About), source card,
  preview, status; light (default), dark and system themes; keep high contrast and keyboard behaviour. Screen readers: only a short Narrator
  try by the maintainer (0.7.1 fixes); walk in `docs/testing-screen-readers.md`. Phone camera: laptop side written (ADR 0008 phase 1, `phone_source.*`, `docs/phone-protocol.md`), Android app `android/` written (Kotlin, framework only, CI job `android`); phase 2 adds mDNS discovery and protocol v2 inside TLS (phone certificate remembered after the first right code, checked before the code is sent); released in 0.9.0; phase 4 (preview, screen choices, protocol v3 camera controls from Tumon's Video tab) released in 0.10.0; the maintainer saw the phone camera work in 0.9.0, the 0.10.0 additions are not tried on a real phone yet. Do not describe planned things as existing. App strings go into both
  tables in `cpp/app/strings.h` (English and Bahasa Indonesia).
- **Sources (released in 0.3.0):** camera, screen or window ([ADR 0003](docs/decisions/0003-screen-and-window-sources.md)
  lists the privacy rules: never share by itself, switching or a closed window stops sending, titles not saved).
  Network (RTSP) cameras use FFmpeg 9.1 LGPL DLLs ([ADR 0004](docs/decisions/0004-rtsp-with-ffmpeg.md); build recipe in
  `packaging/ffmpeg`, built to `%USERPROFILE%\deps\tumon-ffmpeg`, set `TUMON_FFMPEG_DIR`; releases must attach FFmpeg's
  source). Tested only with `tools/rtsp_test_server.py`, not yet with the maintainer's Tapo camera. Other programs and AI will later **control** Tumon (like `tapisctl`),
  not send pictures (maintainer's decision, 2026-11-29).
- **Presentation mode (released in 0.5.0):** its own tab; over a screen, window or network source a second camera is
  drawn into a corner (`cpp/src/feeder/pip.*`, read on its own thread, on only while the main source is, never keeps an
  old picture). The maintainer confirmed it with a real camera and in TeamTalk; CPU use is not measured.
- **Update notice (released in 0.6.0):** off by default; `cpp/app/update_check.*` asks GitHub for the latest release
  with WinHTTP and only opens the release page (never an address from the answer). `TUMON_PRETEND_VERSION` tries the
  notice.
- **Background effects (released in 0.7.0):** `cpp/src/feeder/background.*` and `segmenter.*`; ONNX Runtime
  and the model come from `packaging/ai/get-ai.ps1` (`TUMON_AI_DIR`). The runtime is loaded by hand from the program
  folder with `ORT_DISABLE_TELEMETRY=1` (its official builds send telemetry). Never send an unprocessed picture when
  a background is chosen. See ADR 0006. The mask is refined with a guided filter; *Remove my background* (Presentation
  tab) draws only the person. The maintainer reported blur, edges and the cut-out as good with a real camera.
- **Position hints (released in 0.8.0):** `cpp/src/feeder/framing.*` (pure advice and when to say it) and
  `face_finder.*` (the Windows face detector). The maintainer reported that they work well with a real camera. ADR 0007
  stays Proposed until directions and thresholds are confirmed one by one and it is known whether screen readers speak
  them while TeamTalk has the focus.
- **Effects stage A (released in 0.6.0):** `cpp/src/feeder/effects.*` (mirror, flip, turn, zoom, colour, name label)
  and *Pause video* (closes the source, sends a cover).
- **With no source running the camera shows the idle picture** (`cpp/src/source/idle_screen.*`): artwork from
  `assets/idle`, prepared by `tools/make_idle.py` (the spinner position constants there and in `idle_screen.cpp` must
  match). Colour bars are only the fallback if the artwork cannot be loaded.
- **Open: who may write to the frame channel.** Any signed-in user's program can (SECURITY.md). Options were put to
  the maintainer (keep as documented; limit to one account; verified pipe); the recommendation was to keep it for now
  and revisit together with code signing. No choice has been made, though other programs only need to control
  Tumon, which favours closing the channel to everyone but Tumon later.
- **Do not copy code, names or assets from Iriun, OBS or SplitCam.** Study behaviour, write our own.
  Microsoft's VCamSample (MIT) is the permitted reference for the Media Foundation pattern; credit it
  in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) if code is adapted.
- **Accessibility is a requirement, not polish.** See [docs/accessibility.md](docs/accessibility.md).
- **Private information.** Keep personal details (names, emails, local paths, machine names) out of
  commits, docs and issue text. Findings are written with product versions only.
