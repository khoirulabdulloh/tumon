# 0008: Phone camera: a Kotlin Android app sending H.264 over TCP, the same path for Wi-Fi and USB

- Status: Proposed
- Date: 2026-12-09

## Context

The maintainer wants an Android app that lets Tumon use the phone's camera as a source, on the same Wi-Fi network or
over USB (Milestone 3 in the [roadmap](../../ROADMAP.md)). Nothing is built yet; this record fixes the direction
before code is written.

What already exists on the laptop side: the network camera source (`cpp/src/feeder/rtsp_source.*`,
[ADR 0004](0004-rtsp-with-ffmpeg.md)) opens a stream with FFmpeg, decodes it with FFmpeg's own H.264 decoder and
converts it to 1280x720 YUY2. Everything after that (effects, background, position hints, presentation mode, the
idle picture, the privacy rules of [ADR 0003](0003-screen-and-window-sources.md)) works on any decoded picture.

Options weighed for the transport:

| Option | For | Against |
|---|---|---|
| RTSP server on the phone | Laptop side works today with the network source | A server on the phone is more work; pairing and encryption are hard to add; RTSP over TCP is not encrypted in Tumon |
| WebRTC | Built-in encryption, low delay | Large dependency on both sides; its NAT traversal is not needed on a local network or USB |
| MJPEG over HTTP | Very simple | Five to ten times the bandwidth of H.264 for the same picture; stalls on busy Wi-Fi |
| **H.264 over our own small TCP protocol** | Hardware encoder on the phone, FFmpeg decoder already in Tumon, full control of pairing and encryption, identical over Wi-Fi and USB | We write and maintain the protocol and the phone app |

For the phone app stack, Kotlin and a Rust core were weighed. The heavy work on the phone (camera, encoder) is done by
Android APIs; a Rust core would add JNI and the NDK without taking work away.

## Decision

- **Phone app:** Kotlin with the Android framework only (no AndroidX or other libraries): Camera2 for the camera,
  MediaCodec for hardware H.264 encoding, plain Views for the interface. Camera capture runs in a foreground service of
  type camera, so Android shows its notification while the camera is in use. Android 8.0 (API 26) or newer.
  *Changed while building phase 1 (2026-12-09):* CameraX and Jetpack Compose were the first plan; plain Views and
  Camera2 keep the app free of libraries and small, Views have long-proven TalkBack support, and Camera2 can draw
  straight into the encoder's surface. Phase 1 has no picture on the phone itself (Tumon shows the preview).
- **Transport:** the phone listens on a TCP port; Tumon connects. One connection carries a short handshake and then
  H.264 (Annex B) with a small frame header. The exact message layout is written down in `docs/` with the first
  implementation and versioned from the first byte.
- **USB uses the same TCP path**, in two ways: USB tethering (the phone appears as a network adapter; no developer
  options needed, so this is the first one documented) and `adb forward` as an option for a steadier link. Whether
  `adb` may be shipped in the installer is checked before it is offered.
- **Laptop side:** a new source kind *Phone camera* in the Qt app and a `PhoneSource` in `cpp/src/feeder` that
  reuses the FFmpeg decoding and YUY2 conversion of `RtspSource` (moved into a shared helper). FFmpeg stays in the
  app process, as in ADR 0004.
- **Delay target:** under 150 ms from the phone to the virtual camera on 5 GHz Wi-Fi or USB. Starting point:
  1280x720 at 30 frames per second, 2 to 4 Mbit/s, no B-frames, a keyframe every 1 to 2 seconds, `KEY_LOW_LATENCY`
  where the phone supports it; FFmpeg on the laptop with `nobuffer` and `low_delay`. Measured, not assumed.
- **Pairing and privacy:** the first connection shows a 6-digit code on the phone that is typed into Tumon. After
  pairing the connection is encrypted with TLS and each side remembers the other's certificate. The phone sends no
  picture before *Start* is pressed on the phone, and stops when the connection drops. Tumon finds phones with mDNS
  (DNS-SD) and also accepts an address typed by hand.
- **Accessibility (TalkBack):** every control has a spoken label; one large Start/Stop control; connection changes
  ("Connected to laptop", "Laptop disconnected") are announced and also felt as a short vibration; the pairing code
  can be read digit by digit; text follows the system size; the app is tried with TalkBack and Switch Access before
  each release. Strings in English and Bahasa Indonesia, as in the Windows app.
- **No code from DroidCam, Iriun or similar apps.** scrcpy (Apache 2.0) may be studied for how it uses the Android
  camera and encoder; credit it in THIRD_PARTY_NOTICES.md if code is adapted.

## Phases

0. Measure first, no code: a ready-made RTSP camera app on the phone with Tumon's network source, to see the delay
   of today's decoding path.
1. Minimum app: Kotlin app and `PhoneSource`, Wi-Fi, address typed by hand.
2. Pairing, TLS and mDNS discovery. Built as: mDNS `_tumon-camera._tcp`; TLS with the phone's self-signed
   Keystore certificate, which Tumon remembers after the first right code and checks before sending the code
   (trust on first use, the maintainer's choice on 2026-12-09). Only the laptop remembers the phone: the phone keeps
   asking for the code, which stands in for remembering the laptop. Fingerprint comparison or a PAKE can come later.
3. USB: tethering guide, then `adb forward` as an option. Built as: *Connect over USB* runs the user's own adb
   (not bundled) and connects to 127.0.0.1.
4. Tumon controls the phone: front or back camera, torch, focus; warnings for low battery and heat. First step
   built (2026-12-12, on the phone only, no protocol change): a preview on the phone while sending, switching
   cameras without reconnecting, and screen choices (mirror the preview, rule-of-thirds grid, dim the screen).
   Mirror stays a preview choice: the encoder takes the camera's Surface directly, so mirroring what is sent would
   need a GPU pass; Tumon's own *Mirror* effect does that on the laptop. Second step built (2026-12-12): protocol
   version 3 carries the camera's controls (camera, zoom, light, automatic and manual focus, exposure, white balance)
   from the phone and changes from Tumon, shown under *Phone camera* on Tumon's Video tab. Both sides still speak
   version 2 with a 0.9.x counterpart. Next: the phone's microphone (its own decision), warnings for low battery and
   heat.
5. Release the APK (GitHub first, then F-Droid or Google Play). iPhone stays a stretch goal.

## Consequences

- A second code base in a second language (Kotlin) with its own build, signing key and release steps.
- Tumon's laptop side stays C++; the new part is small because decoding already exists.
- Our own protocol means our own security review: the phone's port must accept nothing before pairing, and the
  decoder parses data from the network, so FFmpeg updates matter even more (ADR 0004).
- USB tethering and `adb` behave differently between phone makers; this needs testing on more than one phone.
- H.264 patent remarks in ADR 0004 apply to the phone's encoder as well.
- Revisit if phase 0 shows that the delay comes from decoding on the laptop (then try Windows' hardware decoder), or
  if the maintainer prefers RTSP for compatibility with other receivers.
