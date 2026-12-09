# Security policy

## Supported versions

Tumon 0.8.0 is an early version. Only the latest version receives security fixes.

## Reporting a vulnerability

Please do **not** open a public issue. Use GitHub's private reporting:
**Security → Report a vulnerability** on the
[repository](https://github.com/khoirulabdulloh/tumon/security). Include what you found, how to
reproduce it and the Windows build. You will get an answer as soon as the maintainer can; please allow
reasonable time before disclosing.

## Areas that matter most

- **The virtual camera runs inside a Windows system service** (Frame Server). A bug there can crash
  every app using a camera or run code with that service's rights. The frame channel from the app to
  the camera is treated as untrusted input.
- **The frame channel is shared memory that any interactively logged-on user's program may write to.** It is how a
  feeder program hands pictures to the camera inside the Frame Server. The source validates every field it reads
  and never trusts sizes from the writer, but another program running as a logged-on user could still show its own
  pictures through Tumon Camera (spoofing). Restricting writers to one signed feeder process is on the to-do list.
- **Installer and registration** change the system and must be signed and cleanly reversible.
- **Network cameras** make the app read data from the network with FFmpeg. It runs in the app, not in
  the camera service; it connects only to the address you type; keep it updated. The video and the password cross
  your network unencrypted (plain RTSP).
- **Phone camera (from the next release, with the Tumon phone app in `android/`; not yet tried on a real phone)**: the phone app listens on a
  local-network port only while *Start* is on in it, and sends video only to a laptop that gives the six-digit code
  shown on the phone (three wrong codes lock it for 30 seconds). Tumon connects only to the address you type and
  decodes the stream with FFmpeg in the app. Version 2 of the [protocol](docs/phone-protocol.md) runs inside **TLS**:
  the code and the video are encrypted. The phone's self-signed certificate (key kept in the Android Keystore) is
  remembered after the first right code, and later checked before the code is sent; a changed certificate stops the
  connection until you choose *Forget the paired phone*. An attacker present at the very first pairing could still
  relay it (no fingerprint comparison yet). Never forward the phone's port to the internet.

See also [PRIVACY.md](PRIVACY.md).
