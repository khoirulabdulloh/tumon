<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo/tumon-logo-white-360.png">
    <img src="assets/logo/tumon-logo-360.png" width="200" alt="Tumon">
  </picture>
</h1>

<p align="center">
  <b>A virtual camera for Windows 11 that TeamTalk can see and set up by itself.</b>
</p>

<p align="center">
  Tumon takes the picture from your laptop camera, a screen, a window or a network camera and presents it as a camera called
  <i>Tumon Camera</i>. <b>TeamTalk 5</b> lists it and fills in its resolution list, so there is no
  "custom video format" to type.<br>
  <i>By SkillsHUB Electronics. Sister project of <a href="https://github.com/khoirulabdulloh/tapis">Tapis</a>, the microphone noise filter.</i>
</p>

<p align="center">
  <a href="https://github.com/khoirulabdulloh/tumon/releases"><img alt="Latest release" src="https://img.shields.io/github/v/release/khoirulabdulloh/tumon?include_prereleases&style=flat-square&color=1f6feb&label=release"></a>
  <a href="https://github.com/khoirulabdulloh/tumon/actions/workflows/ci.yml"><img alt="CI status" src="https://img.shields.io/github/actions/workflow/status/khoirulabdulloh/tumon/ci.yml?style=flat-square&label=CI"></a>
  <img alt="Runs on Windows 11" src="https://img.shields.io/badge/runs%20on-Windows%2011-0f62c9?style=flat-square&logo=windows&logoColor=white">
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-1f6feb?style=flat-square"></a>
  <br>
  <img alt="Written in C++17" src="https://img.shields.io/badge/written%20in-C%2B%2B17-0f62c9?style=flat-square&logo=cplusplus&logoColor=white">
  <img alt="Offers YUY2 video" src="https://img.shields.io/badge/video-YUY2%20%C2%B7%20up%20to%201280%C3%97720-1f6feb?style=flat-square">
  <img alt="English and Bahasa Indonesia" src="https://img.shields.io/badge/interface-English%20%C2%B7%20Bahasa%20Indonesia-0f62c9?style=flat-square">
  <a href="https://github.com/khoirulabdulloh/tumon/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/khoirulabdulloh/tumon/total?style=flat-square&color=1f6feb"></a>
</p>

<p align="center">
  <a href="https://github.com/khoirulabdulloh/tumon/releases"><img alt="Download for Windows" src="https://img.shields.io/badge/Download%20for%20Windows-0f62c9?style=for-the-badge&logo=windows&logoColor=white" height="40"></a>
</p>

> **Early version.** Tried on one Windows 11 PC with TeamTalk 5.23 and its built-in camera. The installer is **not
> code-signed**. Read the [known limitations](docs/release-notes/v0.10.0.md#known-limitations) first.
> Bahasa Indonesia: lihat [catatan rilis](docs/release-notes/v0.10.0.md#bahasa-indonesia).

<p align="center">
  <a href="#a-tour">A tour</a> ·
  <a href="#why-tumon">Why Tumon</a> ·
  <a href="#what-works-today">What works today</a> ·
  <a href="#install">Install</a> ·
  <a href="#build-from-source">From source</a> ·
  <a href="#architecture">Architecture</a> ·
  <a href="#roadmap">Roadmap</a> ·
  <a href="#contributing">Contributing</a> ·
  <a href="#license-privacy-and-credits">License</a>
</p>

## A tour

<table>
<tr>
<td width="42%" valign="top"><img src="docs/images/app.png" alt="The Tumon window: a header with the Tumon logo; a row of tabs, Video, Guide, Settings and About; a card with a camera icon labelled Video source, the list showing Surface Camera Front with a greyed Network camera settings button under it, a Refresh list button and a large blue Start button; a wide preview showing the Tumon logo artwork with the words Press Start to see the picture, and a Show preview check box; at the bottom a status card saying Stopped" width="100%"><p align="center"><sub><b>The app.</b> Choose a source, press Start. The TeamTalk settings are on the <i>Guide</i> tab, where a screen reader can read them.</sub></p></td>
<td width="58%" valign="top"><img src="docs/images/camera-idle.png" alt="The picture Tumon Camera shows with no source: the Tumon logo and the words Virtual Camera on a light blue background, with a turning circle underneath" width="100%"><p align="center"><sub><b>No source yet.</b> The logo with a turning circle, so the other side can tell the video is alive.</sub></p></td>
</tr>
</table>

## Why Tumon

TeamTalk is popular with blind and low-vision users, and it is picky about cameras:

- **It lists only real Windows cameras** (Media Foundation). OBS Virtual Camera and recent SplitCam are DirectShow
  filters, so TeamTalk does not show them.
- **It fills its resolution list only from YUY2 formats.** A laptop camera that offers only NV12 leaves you typing a
  "custom video format", and it fails if one number is wrong.

Tumon is a real Windows camera that offers YUY2 and converts what your camera gives. The measurements behind this are
in [docs/research](docs/research/teamtalk-iriun-findings.md), and the decision is
[ADR 0001](docs/decisions/0001-media-foundation-virtual-camera.md).

- **Camera on only while needed.** Your real camera opens when a program uses Tumon Camera and closes afterwards. The app's
  preview also turns the camera on, while Start is on and the window is visible.
- **Built for keyboard and screen readers.** Standard widgets, keyboard shortcuts, in English and Bahasa Indonesia.
- **Local.** Tumon sends nothing off your PC by itself; it only connects to a network camera you set up, and, if you
  turn it on, asks GitHub whether a newer version exists.
  MIT-licensed source.

## What works today

| Area | Highlights |
|---|---|
| **Virtual camera** | "Tumon Camera" as a permanent Windows camera; YUY2, NV12, RGB32 and I420 at 320x240, 640x480 and 1280x720, 30 fps |
| **Sources** | A laptop camera (USB webcams are not yet tested), a screen, an application window, or a network (RTSP) camera (not yet tried with a real one) |
| **Picture** | Fitted into the chosen size without stretching |
| **Effects** | Mirror, turn, zoom, colour, a name on the video, and *Pause video* (from 0.6.0) |
| **Backgrounds** | Blur, a colour or a picture behind you, or only you over a presentation, worked out on your PC (from 0.7.0) |
| **Presentation mode** | Your camera in a chosen corner over a screen, window or network picture (from 0.5.0) |
| **App** | Source list, preview, Start and Stop, tray icon, start sending on open, open at sign-in |
| **Interface** | English and Bahasa Indonesia; not yet tried by a screen-reader user |
| **TeamTalk** | Listed by TeamTalk 5.23, resolution list filled, video received by a second PC |

Details for each release are in the [changelog](CHANGELOG.md); what comes next is in the [roadmap](ROADMAP.md).

## Install

1. Download **`Tumon-Setup-<version>.exe`** from the [releases page](https://github.com/khoirulabdulloh/tumon/releases).
2. Run it (administrator). The installer is not code-signed, so Windows SmartScreen may warn: compare the file's
   SHA-256 with the one on the release page, then choose *More info* and *Run anyway*.
3. Open **Tumon**, choose a source, press **Start**.
4. In TeamTalk, *Preferences › Video Capture*: device **Tumon Camera**, **640x480, FPS 30**, image format **YUY2**.
   Then turn on video transmission.

Something not working? See [troubleshooting](docs/troubleshooting.md).

## Build from source

Needs Visual Studio 2022 Build Tools (C++ and the Windows 11 SDK), CMake and, for the app, Qt
([docs/building.md](docs/building.md)). Build outside synced folders:

```powershell
git clone https://github.com/khoirulabdulloh/tumon
cd tumon
cmake -S cpp -B $env:USERPROFILE\build\tumon -G "Visual Studio 17 2022" -A x64
cmake --build $env:USERPROFILE\build\tumon --config Release
ctest --test-dir $env:USERPROFILE\build\tumon -C Release --output-on-failure
```

Network cameras additionally need FFmpeg (see [docs/building.md](docs/building.md)). The tests need no installation or administrator rights. The installer and trying the camera are covered in
[docs/building.md](docs/building.md) and [tools/test-camera](tools/test-camera/README.md).

## Architecture

```
Camera ─▶ Tumon.exe (read, convert to YUY2) ─▶ shared memory ─▶ Tumon Camera ─▶ TeamTalk
                                                                (in the Windows camera service)
```

| Layer | Path | Job |
|---|---|---|
| Camera | [`cpp/src/source`](cpp/src/source) | Media Foundation media source, loaded by the Windows Frame Server |
| Channel | [`cpp/src/channel`](cpp/src/channel) | Shared-memory hand-over of pictures from the app to the camera |
| Engine | [`cpp/src/feeder`](cpp/src/feeder) | Reads the real camera only while Tumon Camera is in use or the preview is shown |
| App | [`cpp/app`](cpp/app) | Qt Widgets window and tray icon ([ADR 0005](docs/decisions/0005-qt-widgets-app.md)) |
| Tools | [`cpp/tools`](cpp/tools) | Register the camera, feed from a terminal, self-test, list camera formats |
| Packaging | [`packaging/windows`](packaging/windows) | Inno Setup installer |

More in [docs/architecture.md](docs/architecture.md) and the [documentation index](docs/README.md).

## Roadmap

Tumon is an **early version**. Ideas being worked on or considered include testing USB webcams and more PCs, a
code-signed installer, limiting who can send pictures to the camera, simple effects (flip, crop, brightness) and a
phone as a camera. Details: [ROADMAP.md](ROADMAP.md).

## Contributing

Bug reports, feature ideas and pull requests are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md),
use the [issue templates](https://github.com/khoirulabdulloh/tumon/issues/new/choose), and report security
problems privately as described in [SECURITY.md](SECURITY.md). Everyone taking part follows the
[code of conduct](CODE_OF_CONDUCT.md). AI agents: start with [AGENTS.md](AGENTS.md).

## License, privacy and credits

Tumon's source code is under the [MIT License](LICENSE). Releases from 0.3.0 include FFmpeg (LGPL 2.1 or later) as separate DLLs; from 0.4.0 they also include Qt (LGPL v3), and from 0.7.0 ONNX Runtime (MIT) and a segmentation model (Apache 2.0). Copyright (c) 2026 SkillsHUB Electronics. The camera follows
the pattern shown by Simon Mourier's MIT-licensed VCamSample; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
The [privacy policy](PRIVACY.md) explains what happens to your video.

Tumon is not affiliated with Iriun, OBS, SplitCam or BearWare.dk (TeamTalk). Those names are used only to say what
Tumon works with or was compared against.

<p align="center">
  <img src="assets/logo/tumon-icon.png" width="28" alt=""><br>
  <sub>Made by <a href="https://github.com/khoirulabdulloh">SkillsHUB Electronics</a>.</sub>
</p>
