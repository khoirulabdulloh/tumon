# Phone camera protocol, version 3

How the Tumon phone app and Tumon on the laptop talk ([ADR 0008](decisions/0008-phone-camera-over-tcp.md)). The
laptop side is `cpp/src/feeder/phone_protocol.*` (wire format, unit-tested) and `cpp/src/feeder/phone_source.*`
(connection and decoding). `tools/phone_test_server.py` is a pretend phone for tests without a phone.

**Status:** both sides exist (Tumon: `phone_source.*`; phone: `android/`), built and tested in CI, not yet tried
together on a real phone or released. Version 3 adds the phone's camera controls (below) and is otherwise version 2,
which runs everything inside TLS. Both sides still speak version 2 with the other side's 0.9.x release: the phone
answers a version 2 hello without controls, and Tumon, when a phone closes the connection after a version 3 hello
without answering (the phone app of 0.9.x), connects once more with a version 2 hello. Version 1 was the same
without TLS; it was never released and is no longer accepted by either side.

## Connection

- The phone listens on TCP port **47810** (the user may change it; Tumon accepts `host:port`) while *Start* is on in
  the phone app, and only then. Tumon connects. One laptop at a time.
- Over USB the same connection is used: with USB tethering the phone has an address on the cable's network; with
  `adb forward tcp:47810 tcp:47810` Tumon connects to `127.0.0.1`. Tumon's *Connect over USB* button
  (`cpp/src/feeder/phone_usb.*`) finds `adb.exe` (PATH, `ANDROID_HOME`, `ANDROID_SDK_ROOT`,
  `%LOCALAPPDATA%\Android\Sdk\platform-tools`), runs that command and fills in the address. The forwarding lasts
  until the cable is pulled or adb's server stops; press the button again then. TLS and pairing are the same as on
  Wi-Fi, so a paired phone stays paired over USB.
- All numbers are big-endian.

## TLS and pairing (version 2)

- Right after TCP connects, the laptop starts TLS (1.2 or newer; Tumon's Schannel client asks for 1.2). Everything
  below, from the hello on, is sent inside it.
- The phone presents a **self-signed certificate** for an EC P-256 key that the app makes once in the Android
  Keystore (`TlsIdentity.kt`); the key never leaves the Keystore. Clearing the app's data makes a new key.
- Tumon does not check the certificate against any authority. Instead it **remembers** it: the fingerprint is the
  SHA-256 of the certificate (DER), written as 64 lowercase hex digits. The first time, Tumon has no fingerprint,
  sends the code, and saves the fingerprint once the code was accepted and the first picture has arrived
  (trust on first use, confirmed by the code).
- Later connections check the fingerprint **before the code is sent**. If it differs, Tumon closes the connection
  without sending the code, shows "the phone's identity changed", and never retries by itself. *Forget the paired
  phone* in the phone camera dialog clears the saved fingerprint, so the next right code pairs again.
- What this protects: nobody on the network can see the pictures or the code, and once paired another device cannot
  pretend to be the phone. Not protected: an attacker present at the very first pairing who relays it (no
  fingerprint comparison or PAKE yet; the maintainer's choice, 2026-12-09, can be added later).

## Finding the phone

While Start is on, the phone announces itself with DNS-SD over mDNS: service type `_tumon-camera._tcp`, instance
name `Tumon - <phone model>`, its port, and the TXT entry `v=3` (the newest protocol version it speaks). Tumon's *Find phones* button
(`cpp/src/feeder/phone_finder.*`, Windows' DNS-SD functions) lists the phones it hears for three seconds; choosing
one fills in the address. Typing the address by hand always works too, for networks that block multicast and for USB.

## Hello (laptop to phone, 16 bytes)

| Bytes | Value |
|---|---|
| 0-7 | ASCII `TUMONPH1` |
| 8 | protocol version, 3 (2 for a phone app of 0.9.x) |
| 9 | length of the code, 6 |
| 10-15 | the pairing code: six ASCII digits shown on the phone |

## Reply (phone to laptop, 14 bytes)

| Bytes | Value |
|---|---|
| 0-7 | ASCII `TUMONPH1` |
| 8 | status: 0 accepted, 1 wrong code, 2 busy (another laptop is connected), 3 locked |
| 9 | reserved, 0 |
| 10-11 | picture width being sent (information only) |
| 12-13 | picture height being sent (information only) |

After any status but 0 the phone closes the connection. After three wrong codes the phone answers *locked* to
everyone for 30 seconds without looking at the code. Tumon does not try again by itself after *wrong code* or
*locked*: it waits until the user corrects the code, so it never locks the phone.

## Packets (phone to laptop, after an accepted reply)

Each packet is a 13-byte header and a payload:

| Bytes | Value |
|---|---|
| 0-3 | payload length; at most 4 MiB, more breaks the connection |
| 4 | flags: 1 = parameter sets (SPS and PPS), 2 = key frame, 4 = camera controls (version 3, not a picture) |
| 5-12 | time the picture was taken, in microseconds (any start) |

- The payload is H.264 in Annex B form (start codes). The phone sends the parameter sets before the first key
  frame and again whenever they change; Tumon puts the latest ones in front of every key frame and skips pictures
  until the first key frame.
- A packet with length 0 is a keep-alive. The phone sends one every second when it has no picture to send. Tumon
  gives up after 10 seconds without any byte.
- Suggested encoding: 1280x720 at 30 pictures per second, 2 to 4 Mbit/s, baseline or main profile without B-frames,
  a key frame every 1 to 2 seconds, low latency on.

## Camera controls (version 3)

A packet with flag 4 carries the camera's controls instead of a picture. The phone sends it when the camera opens,
after every change (from the laptop or on the phone) and when the other camera is chosen, because each camera offers
different ones. Tumon never gives it to the decoder. Its payload:

| Bytes | Value |
|---|---|
| 0 | number of controls, at most 32 |
| then per control, 13 bytes | id (1 byte), minimum, maximum and current value (each 4 bytes, signed) |

A control is listed only if this camera has it. Tumon leaves out ids it does not know (a newer phone app) and refuses
a whole list that is cut short, has a value outside its range, a range upside down or an id twice.

| Id | Control | Values |
|---|---|---|
| 1 | Camera | 0 back, 1 front (listed only if the phone has both) |
| 2 | Zoom | percent, 100 = none, up to the camera's digital zoom (at most 1000) |
| 3 | Light (torch) | 0 off, 1 on (only a camera with a flash) |
| 4 | Automatic focus | 0 off, 1 on (only if the lens can also be focused by hand) |
| 5 | Focus | 0 far (infinity) to 100 the nearest the lens can focus; choosing it turns automatic focus off |
| 6 | Exposure | the camera's exposure compensation steps, 0 normal |
| 7 | White balance | 0 automatic, 1 incandescent, 2 fluorescent, 3 daylight, 4 cloudy (a kind the camera lacks counts as automatic) |

Zoom, light and focus start again when the camera changes; exposure and white balance are kept.

## Laptop to phone after the hello

With version 3, Tumon may send control changes, 6 bytes each: kind (1 = set), the control's id, and the value
(4 bytes, signed). The phone ignores a change to a control it did not list or a value outside the range, and closes
the connection on any other kind. With version 2 Tumon sends nothing after the hello.
