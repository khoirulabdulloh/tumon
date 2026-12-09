# Architecture decision records

A short record for each hard-to-reverse choice: what we decided, why, and what we gave up. Records are
never deleted; a changed decision gets a new record that supersedes the old one.

| # | Title | Status |
|---|---|---|
| [0001](0001-media-foundation-virtual-camera.md) | Use a Media Foundation virtual camera, not a DirectShow filter | Accepted |
| [0002](0002-native-win32-app.md) | Build the app as a native Windows program in C++ | Superseded by 0005 |
| [0003](0003-screen-and-window-sources.md) | Screens and windows are video sources, captured with Windows.Graphics.Capture | Accepted |
| [0004](0004-rtsp-with-ffmpeg.md) | Network (RTSP) cameras through FFmpeg, built as LGPL DLLs | Accepted |
| [0005](0005-qt-widgets-app.md) | Build the app with Qt Widgets (C++) | Accepted |
| [0006](0006-onnx-runtime-for-segmentation.md) | Run person segmentation with a bundled ONNX Runtime | Accepted |
| [0007](0007-spoken-framing-hints.md) | Spoken hints about the face's position, with the Windows face detector | Proposed |
| [0008](0008-phone-camera-over-tcp.md) | Phone camera: a Kotlin Android app sending H.264 over TCP, the same path for Wi-Fi and USB | Proposed |

## Template

Copy this into `NNNN-short-title.md`:

```markdown
# NNNN: Title

- Status: Proposed | Accepted | Superseded by NNNN
- Date: YYYY-MM-DD

## Context
What problem, what constraints, what evidence.

## Decision
What we will do.

## Consequences
What gets easier, what gets harder, what we give up, what to revisit.
```
