# Phone camera protocol, version 1

How the Tumon phone app and Tumon on the laptop talk ([ADR 0008](decisions/0008-phone-camera-over-tcp.md)). The
laptop side is `cpp/src/feeder/phone_protocol.*` (wire format, unit-tested) and `cpp/src/feeder/phone_source.*`
(connection and decoding). `tools/phone_test_server.py` is a pretend phone for tests without a phone.

**Status:** both sides exist (Tumon: `phone_source.*`; phone: `android/`), built and tested in CI, not yet tried together on a real phone or released. Version 1 is
**not encrypted**: pairing with TLS is phase 2 of the ADR. Use it only on a network you trust, or over USB.

## Connection

- The phone listens on TCP port **47810** (the user may change it; Tumon accepts `host:port`) while *Start* is on in
  the phone app, and only then. Tumon connects. One laptop at a time.
- Over USB the same connection is used: with USB tethering the phone has an address on the cable's network; with
  `adb forward tcp:47810 tcp:47810` Tumon connects to `127.0.0.1`.
- All numbers are big-endian.

## Finding the phone

While Start is on, the phone announces itself with DNS-SD over mDNS: service type `_tumon-camera._tcp`, instance
name `Tumon - <phone model>`, its port, and the TXT entry `v=1`. Tumon's *Find phones* button
(`cpp/src/feeder/phone_finder.*`, Windows' DNS-SD functions) lists the phones it hears for three seconds; choosing
one fills in the address. Typing the address by hand always works too, for networks that block multicast and for USB.

## Hello (laptop to phone, 16 bytes)

| Bytes | Value |
|---|---|
| 0-7 | ASCII `TUMONPH1` |
| 8 | protocol version, 1 |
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
| 4 | flags: 1 = parameter sets (SPS and PPS), 2 = key frame |
| 5-12 | time the picture was taken, in microseconds (any start) |

- The payload is H.264 in Annex B form (start codes). The phone sends the parameter sets before the first key
  frame and again whenever they change; Tumon puts the latest ones in front of every key frame and skips pictures
  until the first key frame.
- A packet with length 0 is a keep-alive. The phone sends one every second when it has no picture to send. Tumon
  gives up after 10 seconds without any byte.
- Suggested encoding: 1280x720 at 30 pictures per second, 2 to 4 Mbit/s, baseline or main profile without B-frames,
  a key frame every 1 to 2 seconds, low latency on.

## Laptop to phone after the hello

Nothing yet. Later versions (camera switching, torch) will add messages; the version byte changes when they do.
