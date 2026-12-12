# Tumon phone app (Android)

Sends the phone's camera to Tumon on a laptop, over the same Wi-Fi network or a USB cable
([ADR 0008](../docs/decisions/0008-phone-camera-over-tcp.md), protocol in `docs/phone-protocol.md`).

**Status:** first version (phase 1 of the ADR). Built and unit-tested in CI only; **not yet tried on a real phone**.
Not released: the APK from CI is a debug build.

## Using it

1. Install the APK (CI artifact `tumon-phone-debug-apk`) and open **Tumon Camera**.
2. Press **Start**. Android asks for the camera (and on Android 13 and later, notifications).
3. The screen shows the phone's address and a six-digit **pairing code**.
4. In Tumon on the laptop choose **Phone camera (Tumon app)**, open **Phone camera settings...**, press **Find phones**
   (or type the address), type the code, and press **Start**. While Start is on the phone announces itself on the
   network as "Tumon - " and its model.
5. The camera turns on only while the laptop is connected; the phone vibrates once when it connects and three times
   when it goes. **Stop** ends everything.
6. While a laptop is connected the app shows a **preview** of the camera, and the screen stays on while the app is
   open (locking the phone does not stop sending). Choosing the other camera switches at once, without
   reconnecting. Under *This phone's screen*: **Mirror the preview** (only the phone's screen; for the laptop's
   picture use *Mirror* on Tumon's *Effects* tab), **Show a grid** (rule of thirds, only on the phone) and **Dim the
   screen while sending** (to save power).
7. Tumon on the laptop (the same or a newer version) can change the camera too: under *Phone camera* on its *Video*
   tab it offers the back or front camera, zoom, the light, focus, exposure and white balance, as far as this
   phone's camera has them. Zoom, light and focus start again when the camera changes.

Over USB: turn on **USB debugging** in the phone's developer options, connect the cable, allow the computer on the
phone, and press *Connect over USB* in Tumon's phone camera settings (it runs `adb forward tcp:47810 tcp:47810` and
fills in `127.0.0.1`; Tumon needs Android's platform tools, `adb`, on PATH or in the Android SDK folder). Without
adb, turn on **USB tethering** and type the address shown.

The picture comes in the camera's own orientation (landscape): stand the phone sideways, or use *Turn* on Tumon's
*Effects* tab. For the front camera, *Mirror* is there too.

## Accessibility

Required, as for the Windows app ([docs/accessibility.md](../docs/accessibility.md)):

- Every control has a spoken name; headings divide the screen; the status line and short messages are live regions,
  so TalkBack says changes without moving focus.
- The pairing code is read digit by digit.
- Touch targets are at least 48 dp (Start is larger); text sizes follow the system font size; the screen scrolls.
- Colours come from the system theme (light or dark), so high-contrast text and colour inversion work.
- Connecting and disconnecting are also felt as vibrations.

To check before a release: TalkBack (swipe through the whole screen, Start, New code, camera choice, the preview and
the three screen choices), Switch Access,
the largest font size and display size, and dark mode.

## Privacy

Video goes only to a laptop that gives the pairing code, only while Start is on, and straight to that laptop: there
is no server and no account. The app asks for no location or storage permission and includes no analytics or other
libraries. The code is kept on the phone and left out of backups. Everything is sent inside TLS (protocol version 2): the app makes
its own key once in the Android Keystore, and Tumon remembers the phone's certificate after the first right code.
Clearing the app's data makes a new key, so Tumon must then *Forget the paired phone* and pair again. Three wrong codes block new laptops for 30 seconds.

## Building

Needs JDK 17 and the Android SDK (Android Studio, or the command-line tools with platform 36).

    cd android
    ./gradlew assembleDebug testDebugUnitTest lintDebug

The code is plain Kotlin with the Android framework only: `PhoneProtocol.kt` (wire format and code guard, `TlsIdentity.kt` (TLS key and certificate),
unit-tested), `StreamServer.kt` (TCP), `H264Encoder.kt` (MediaCodec), `CameraFeed.kt` (Camera2: encoder and preview
Surfaces, switching cameras), `StreamService.kt` (foreground service), `MainActivity.kt` (the screen, preview fitting)
and `GridOverlay.kt` (the grid). Strings are in `res/values` (English) and `res/values-in`
(Bahasa Indonesia); add every string to both.
