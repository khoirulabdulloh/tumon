# Privacy

*For Tumon 0.10.0, which sends nothing off the PC by itself (it can connect to a network camera you set up, and can check for updates if
you turn that on, both below). This page is updated before any version that
sends data anywhere.*

- **Video is processed on your PC.** Frames from your cameras are passed from the Tumon app to the virtual
  camera on the same computer and then to the apps you choose. Tumon does not record video to disk and
  does not upload it.
- **Phone as a camera (from 0.9.0)** sends video from your phone to your PC over your local network or USB.
  It does not go through any server of ours.
- **The real camera is on only while it is needed.** Tumon opens your webcam or laptop camera only while some
  program is actually using Tumon Camera, and closes it again afterwards, so the camera's light is off otherwise.
- **Preview (from 0.3.0).** The app can show your camera in its window. While you have pressed
  *Start*, the window is visible and *Show preview* is ticked, the camera is on even if no other program uses it.
  (From 0.4.0 the *Video* tab must also be the open one.) Hiding or minimizing the window, pressing *Stop* or unticking the box ends that. The preview is only drawn on your
  screen; it is not saved or sent anywhere.
- **Presentation mode (from 0.5.0).** If you turn it on, your camera is also on while a screen, window or network
  picture is sent or previewed, and its picture appears in a corner of what others see. It is never saved.
- **Background effects (from 0.7.0).** To find you in the picture, a small model runs **on your PC** with
  Microsoft's ONNX Runtime, which is installed with Tumon and loaded only when a background effect is chosen. No
  picture or result leaves the PC. The runtime's own telemetry, which its official builds have on, is switched off
  by Tumon before the runtime starts. A picture you choose as background is only read from your disk.
- **Position hints (from 0.8.0).** When you ask where your face is, Tumon gives the picture to the face
  detector that is part of Windows, on your PC. It finds that there is a face and where, not whose. Nothing about it
  is saved or sent by Tumon. *Check my position* turns the camera on for a moment if you have pressed *Start* and it
  was off.
- **Pause video (from 0.6.0).** While paused, Tumon closes the camera or screen and sends a still picture instead.
- **Screen and window sharing (from 0.3.0).** When you choose a screen or window and press *Start*,
  everything visible there, including messages and notifications that pop up, goes into Tumon Camera and so to whoever
  sees your video. Sharing never starts by itself, ends when you press *Stop* or close the shared window, and window
  titles are not saved.
- **Network (RTSP) cameras (from 0.3.0).** Only if you set one up and use it, Tumon connects over
  your network to the address you typed and receives that camera's video. Nothing goes to a server of ours. The
  name, address and user name of each saved network camera are stored in your Windows user's registry and the
  password is stored there encrypted with Windows data protection. Plain RTSP is not encrypted on the network.
- **Phone camera (from 0.9.0, with the Tumon phone app for Android; not yet tried on a real phone).** Only if you choose it and press
  *Start*, Tumon connects to the phone address you typed and receives the phone's camera video. Nothing goes to a
  server of ours. The address is stored in your Windows user's registry and the pairing code is stored there
  encrypted with Windows data protection, together with the paired phone's certificate fingerprint (a public value,
  not a secret). The video and the code are encrypted on the network with TLS.
- **Update check (from 0.6.0, off unless you turn it on).** With *Check for updates when Tumon opens* ticked, or
  when you press *Check now*, Tumon asks `api.github.com` for the newest Tumon release. The request names only the
  program (`Tumon`); like any web request it shows GitHub your IP address, and GitHub's own privacy terms apply.
  Nothing is downloaded or installed by itself: *Download* opens the release page in your browser.
- **No accounts, no analytics, no advertising identifiers.**
- **Settings** (chosen camera, whether to start sending when Tumon opens, language) are stored locally for your Windows
  user in the registry. "Open Tumon when I sign in" adds one entry to your user's Run key; unticking it removes it.
- **Other apps** that receive the picture (TeamTalk, Teams, Zoom and so on) have their own privacy
  policies, which Tumon does not control.

If a future feature needs to send anything off the PC, it will be opt-in, listed here exactly, and
described in both English and Bahasa Indonesia first.
