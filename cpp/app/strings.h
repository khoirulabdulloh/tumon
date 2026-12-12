// All user-visible texts, English and Bahasa Indonesia. Add a string to BOTH tables.
// "&" marks the keyboard shortcut (Alt + letter).
#pragma once

namespace tumon {

struct Strings {
    const wchar_t* cameraLabel;
    const wchar_t* refresh;
    const wchar_t* start;
    const wchar_t* stop;
    const wchar_t* statusLabel;
    const wchar_t* autoStart;
    const wchar_t* runAtLogin;
    const wchar_t* languageLabel;
    const wchar_t* languageAuto;
    const wchar_t* exitButton;
    const wchar_t* trayOpen;
    const wchar_t* trayExit;
    const wchar_t* stillRunningTitle;
    const wchar_t* stillRunningText;

    const wchar_t* statusStopped;
    const wchar_t* statusWaiting;
    const wchar_t* statusStreaming;     // %s camera, %u width, %u height
    const wchar_t* statusRate;          // %.0f pictures per second
    const wchar_t* statusProblem;       // %08X error
    const wchar_t* statusMissing;
    const wchar_t* statusAlreadyRunning;
    const wchar_t* statusNotInstalled;
    const wchar_t* statusNoCamera;

    const wchar_t* previewLabel;
    const wchar_t* showPreview;
    const wchar_t* previewStopped;
    const wchar_t* previewOff;
    const wchar_t* previewWaiting;
    const wchar_t* previewShowing;     // %s camera
    const wchar_t* statusPreviewOnly;  // %s source, %u width, %u height

    const wchar_t* sourceMainScreen;  // %d number, %d width, %d height
    const wchar_t* sourceScreen;      // %d number, %d width, %d height
    const wchar_t* sourceWindow;      // %s window title
    const wchar_t* statusWaitingScreen;
    const wchar_t* statusCaptureProblem;  // %08X error
    const wchar_t* statusWindowGone;
    const wchar_t* statusMinimized;
    const wchar_t* statusSourceChanged;

    const wchar_t* sourceNetwork;
    const wchar_t* networkButton;
    const wchar_t* networkTitle;
    const wchar_t* networkAddress;
    const wchar_t* networkUser;
    const wchar_t* networkPassword;
    const wchar_t* networkNote;
    const wchar_t* cancel;
    const wchar_t* networkBadAddress;
    const wchar_t* statusConnecting;
    const wchar_t* statusNetworkProblem;

    const wchar_t* subtitle;
    const wchar_t* tabVideo;
    const wchar_t* tabSettings;
    const wchar_t* tabAbout;
    const wchar_t* groupGeneral;
    const wchar_t* groupBackground;
    const wchar_t* closeNote;
    const wchar_t* traySource;
    const wchar_t* traySettings;
    const wchar_t* stateStopped;  // one or two words shown after "Status:"
    const wchar_t* stateReady;
    const wchar_t* stateSending;
    const wchar_t* statePreview;
    const wchar_t* stateProblem;
    const wchar_t* aboutLabel;
    const wchar_t* aboutText;    // %hs version
    const wchar_t* aboutFfmpeg;
    const wchar_t* aboutKeys;
    const wchar_t* releasesButton;
    const wchar_t* privacyButton;
    const wchar_t* noticesButton;
    const wchar_t* tabGuide;
    const wchar_t* stepLabel;  // %d step number
    const wchar_t* steps[4];
    const wchar_t* tipsLabel;
    const wchar_t* tips;
    const wchar_t* troubleButton;
    const wchar_t* themeLabel;
    const wchar_t* themeLight;
    const wchar_t* themeDark;
    const wchar_t* themeSystem;

    const wchar_t* tabPresentation;
    const wchar_t* insetEnable;
    const wchar_t* insetCameraLabel;
    const wchar_t* insetCornerLabel;
    const wchar_t* corners[4];  // top left, top right, bottom left, bottom right
    const wchar_t* insetSizeLabel;
    const wchar_t* sizes[3];  // small, medium, large
    const wchar_t* insetHint;
    const wchar_t* insetNeedsScreen;
    const wchar_t* insetShown;  // %s corner
    const wchar_t* insetProblem;
    const wchar_t* insetGuide;

    const wchar_t* groupUpdates;
    const wchar_t* checkUpdates;
    const wchar_t* checkUpdatesNote;
    const wchar_t* checkNow;
    const wchar_t* updateChecking;
    const wchar_t* updateNone;       // %1 this version
    const wchar_t* updateFailed;
    const wchar_t* updateTitle;
    const wchar_t* updateText;       // %1 new version, %2 this version
    const wchar_t* updateDownload;
    const wchar_t* updateSkip;
    const wchar_t* updateLater;

    const wchar_t* tabEffects;
    const wchar_t* mirror;
    const wchar_t* flip;
    const wchar_t* rotateLabel;
    const wchar_t* sliders[6];  // zoom, left-right, up-down, brightness, contrast, warmth
    const wchar_t* lowLight;
    const wchar_t* nameLabel;
    const wchar_t* resetEffects;
    const wchar_t* effectsHint;
    const wchar_t* pause;
    const wchar_t* resume;
    const wchar_t* statusPaused;
    const wchar_t* statePaused;
    const wchar_t* coverText;

    const wchar_t* backgroundLabel;
    const wchar_t* backgrounds[8];  // none, slight blur, strong blur, navy, grey, green, white, picture
    const wchar_t* choosePicture;
    const wchar_t* pictureFilter;
    const wchar_t* noPicture;          // the picture choice without a readable picture
    const wchar_t* backgroundProblem;  // added to the status
    const wchar_t* insetCutout;
    const wchar_t* cutoutProblem;      // added to the status

    const wchar_t* positionCheck;
    const wchar_t* positionKeep;
    // Dark, no face, move left, move right, move up, move down, closer, back, good, cannot check (FramingHint).
    const wchar_t* positionHints[10];
    const wchar_t* positionFaces;  // %d faces; added to a hint
    const wchar_t* positionChecking;
    const wchar_t* positionNeedStart;
    const wchar_t* positionPaused;
    const wchar_t* positionCameraOnly;
    const wchar_t* positionWaiting;  // "keep telling me" while the camera is not on

    // The Tumon phone app (ADR 0008).
    const wchar_t* sourcePhone;
    const wchar_t* phoneButton;  // same shortcut letter as networkButton: they are the same button
    const wchar_t* phoneTitle;
    const wchar_t* phoneAddress;
    const wchar_t* phoneCode;
    const wchar_t* phoneNote;
    const wchar_t* phoneBadAddress;
    const wchar_t* phoneBadCode;
    const wchar_t* statusPhoneConnecting;
    const wchar_t* statusPhoneProblem;
    const wchar_t* statusPhoneWrongCode;
    const wchar_t* statusPhoneBusy;
    const wchar_t* phoneFind;
    const wchar_t* phoneFoundLabel;
    const wchar_t* phoneSearching;
    const wchar_t* phoneFoundCount;  // %d phones
    const wchar_t* phoneNoneFound;
    const wchar_t* phoneForget;
    const wchar_t* phonePaired;
    const wchar_t* statusPhoneCertChanged;
    const wchar_t* phoneUsb;
    const wchar_t* phoneUsbWorking;
    const wchar_t* phoneUsbOk;
    const wchar_t* phoneUsbNoAdb;
    const wchar_t* phoneUsbNoPhone;
    const wchar_t* phoneUsbNotAllowed;
    const wchar_t* phoneUsbMany;
    const wchar_t* phoneUsbFailed;

    // Saved network cameras.
    const wchar_t* sourceNetworkNamed;  // %ls: the saved camera's name
    const wchar_t* networkProfileLabel;
    const wchar_t* networkProfileNone;
    const wchar_t* networkSaveNew;
    const wchar_t* networkDelete;
    const wchar_t* networkNameTitle;
    const wchar_t* networkNameLabel;
    const wchar_t* networkDeleteAsk;  // %ls: the saved camera's name
    const wchar_t* networkDefaultName;  // %d
    const wchar_t* networkProfilesNote;
    const wchar_t* statusNetworkLogin;
    const wchar_t* statusNetworkNotFound;
    const wchar_t* statusNetworkUnreachable;

    // The phone's camera controls (Video tab, phone protocol version 3).
    const wchar_t* phoneControlsHeading;
    const wchar_t* phoneControlCamera;
    const wchar_t* phoneCameraBack;
    const wchar_t* phoneCameraFront;
    const wchar_t* phoneControlZoom;
    const wchar_t* phoneControlTorch;
    const wchar_t* phoneControlAutofocus;
    const wchar_t* phoneControlFocus;
    const wchar_t* phoneControlExposure;
    const wchar_t* phoneControlWhiteBalance;
    // Automatic, incandescent, fluorescent, daylight, cloudy (PhoneControlId::WhiteBalance values).
    const wchar_t* phoneWhiteBalances[5];
};

inline const Strings kEnglish = {
    L"Video sour&ce",
    L"&Refresh list",
    L"&Start",
    L"S&top",
    L"S&tatus:",
    L"Start sending when Tum&on opens",
    L"Open Tumon when I sign in to &Windows",
    L"&Language:",
    L"Same as Windows",
    L"E&xit",
    L"&Open Tumon",
    L"E&xit",
    L"Tumon is still running",
    L"Tumon is in the notification area. Open it there, or choose Exit to stop it.",

    L"Stopped. Press Start to send your video to TeamTalk.",
    L"Ready. Your camera turns on when an app (such as TeamTalk) uses Tumon Camera.",
    L"Sending %s at %ux%u.",
    L" About %.0f pictures per second.",
    L"The camera could not be used (error 0x%08X). Tumon will try again. Check Windows Settings, Privacy, Camera, "
    L"and close other apps that use this camera.",
    L"The chosen camera is not connected. Tumon is looking for it.",
    L"Another Tumon program is already sending a camera. Close it first.",
    L"Tumon Camera is not installed on this PC. Run the Tumon installer again.",
    L"No video source found. Connect a camera, then choose Refresh list.",

    L"Preview",
    L"Show pre&view",
    L"Press Start to see the picture.",
    L"Preview is turned off.",
    L"Waiting for the picture...",
    L"Preview of %s",
    L"%s is on at %ux%u for the preview. No app is using Tumon Camera yet.",

    L"Screen %d, main (%dx%d)",
    L"Screen %d (%dx%d)",
    L"Window: %s",
    L"Ready. Sharing starts when an app (such as TeamTalk) uses Tumon Camera.",
    L"The screen or window could not be captured (error 0x%08X). Tumon will try again.",
    L"The chosen window is closed. Choose another source and press Start.",
    L"The shared window is minimized, so the picture does not change. Restore the window.",
    L"Source changed and sending stopped. Press Start to share the new source.",

    L"Network camera (RTSP)",
    L"Network camera setti&ngs...",
    L"Network camera",
    L"&Address (for example rtsp://192.168.1.20:554/stream1):",
    L"Camera &user name:",
    L"Camera &password:",
    L"Use the camera's own account. The password is stored encrypted for your Windows user. "
    L"Network video is read with FFmpeg (LGPL 2.1 or later).",
    L"Cancel",
    L"The address must start with rtsp:// and must not contain the user name or password. Type those in their boxes.",
    L"Connecting to the network camera...",
    L"The network camera cannot be reached, or refused the user name or password. Tumon will try again. Check the "
    L"address, the camera account, and that the camera is on the same network.",

    L"Virtual camera for TeamTalk",
    L"Video",
    L"Settings",
    L"About",
    L"General",
    L"Background and startup",
    L"Closing the window hides Tumon in the notification area.",
    L"Video so&urce",
    L"Settin&gs...",
    L"Stopped",
    L"Ready",
    L"Sending",
    L"Preview only",
    L"Problem",
    L"A&bout Tumon:",
    L"Tumon %hs\r\nA virtual camera for Windows 11 that TeamTalk can use.\r\nBy SkillsHUB Electronics. "
    L"Source code under the MIT License.",
    L"FFmpeg (LGPL 2.1 or later) is included for network cameras.",
    L"Keyboard:\r\nAlt with an underlined letter chooses a control.\r\nCtrl+Tab and Ctrl+Shift+Tab change the tab."
    L"\r\nF5 reloads the list of sources.\r\nEsc hides the window.",
    L"R&eleases page",
    L"&Privacy policy",
    L"Third-part&y notices",
    L"Guide",
    L"Step %d",
    {L"In TeamTalk open Preferences, then Video Capture.",
     L"Video Capture Device: Tumon Camera.",
     L"Video Resolution: 640x480, FPS 30. Image Format: YUY2.",
     L"Turn on video transmission in TeamTalk, and press Start in Tumon."},
    L"If Tumon Camera is missing or shows only the logo:",
    L"Missing from the list: close TeamTalk completely and open it again.\r\n\r\n"
    L"Cameras were added or removed: choose Tumon Camera again, TeamTalk remembers the position in the list.\r\n\r\n"
    L"Only the logo is shown: press Start in Tumon and check the status at the bottom.",
    L"Tr&oubleshooting page",
    L"Theme:",
    L"Light",
    L"Dark",
    L"System",

    L"Presentation",
    L"Show my ca&mera in a corner",
    L"C&amera in the corner:",
    L"Corner:",
    {L"Top left", L"Top right", L"Bottom left", L"Bottom right"},
    L"Size:",
    {L"Small", L"Medium", L"Large"},
    L"Choose the screen or window to present in Video source above, then press Start.",
    L"The chosen video source is a camera, so there is no small picture. Choose a screen or window above.",
    L" Your camera is in the %s corner.",
    L" The small camera cannot be used, so only the main picture is sent.",
    L"Camera",

    L"Updates",
    L"Check for &updates when Tumon opens",
    L"Off unless you turn it on. Checking asks github.com for the newest release; nothing is downloaded by itself.",
    L"Chec&k now",
    L"Checking for a newer version...",
    L"Tumon %1 is the newest version.",
    L"Could not check for updates. Check your internet connection and try again.",
    L"Tumon update",
    L"Tumon %1 is available. You have %2.",
    L"&Download",
    L"&Skip this version",
    L"&Later",

    L"Effects",
    L"M&irror",
    L"&Flip upside down",
    L"Turn:",
    {L"Zoom", L"Move left or right", L"Move up or down", L"Brightness", L"Contrast", L"Warmth"},
    L"Brighten dar&k rooms",
    L"Na&me on the video:",
    L"Reset eff&ects",
    L"These change camera pictures, as others see them. Only the name is also drawn on screens.",
    L"Pause vi&deo",
    L"Resume vi&deo",
    L"Video is paused: others see a still picture, and your camera or screen is not read.",
    L"Paused",
    L"Video paused",

    L"&Background:",
    {L"No change", L"Slight blur", L"Strong blur", L"Navy colour", L"Grey colour", L"Green colour", L"White colour",
     L"A picture of mine"},
    L"Choose &picture...",
    L"Pictures (*.png *.jpg *.jpeg *.bmp)",
    L" No picture can be read, so the background is blurred. Choose a picture on the Effects tab.",
    L" The person cannot be found, so the whole camera picture is blurred.",
    L"Remove my &background",
    L" The person cannot be found, so your camera is left out.",

    L"Check my pos&ition",
    L"&Keep telling me",
    {L"The picture is very dark. Turn on a light.", L"No face found. Face the camera.", L"Move to your left.",
     L"Move to your right.", L"Move up, or tilt the camera down.", L"Move down, or tilt the camera up.",
     L"Come closer to the camera.", L"Move back from the camera.", L"Your position is good.",
     L"The position cannot be checked on this PC."},
    L" There are %d faces; this is about the largest.",
    L"Checking your position...",
    L"Press Start first, then check your position.",
    L"Video is paused. Resume it to check your position.",
    L"Position hints work when the video source is a camera or a network camera.",
    L"Hints come while the camera is on: show the preview, or start video in TeamTalk.",

    L"Phone camera (Tumon app)",
    L"Phone camera setti&ngs...",
    L"Phone camera",
    L"&Address of the phone, as the Tumon phone app shows it (for example 192.168.1.23):",
    L"Pairing &code (the six digits shown on the phone):",
    L"Over USB: turn on USB tethering on the phone and type the address the phone app shows, or run "
    L"adb forward tcp:47810 tcp:47810 and type 127.0.0.1. The code is stored encrypted for your Windows user. "
    L"The video between the phone and this PC is encrypted (TLS).",
    L"Type the phone's address as the phone app shows it, for example 192.168.1.23 or 192.168.1.23:47810.",
    L"The code is the six digits shown in the Tumon phone app.",
    L"Connecting to the phone... If you have not yet, press Start in the Tumon app on the phone.",
    L"The phone cannot be reached. Tumon will try again. Check that the Tumon app on the phone is started, that the "
    L"phone and this PC are on the same network (or the USB cable is connected), and the address.",
    L"The phone refused the code, so Tumon stopped trying. Open Phone camera settings, type the six digits shown on "
    L"the phone, and press OK.",
    L"The phone is sending to another computer. Stop it there first; Tumon will try again.",
    L"Find &phones",
    L"&Found phones:",
    L"Looking for phones on this network...",
    L"Phones found: %d. Choose one to use its address.",
    L"No phone found. Press Start in the Tumon app on the phone and check that both are on the same network, or type "
    L"the address.",
    L"Fo&rget the paired phone",
    L"Paired: Tumon connects only to the phone it paired with, and the video is encrypted. To use another phone, or "
    L"after reinstalling the phone app, forget the paired phone.",
    L"This is not the phone Tumon paired with (or its app was reinstalled), so Tumon did not connect. If it is your "
    L"phone, open Phone camera settings, press Forget the paired phone, then OK.",
    L"Connect over &USB",
    L"Setting up the USB connection...",
    L"USB is ready: the address is now 127.0.0.1. Press Start in the Tumon app on the phone, then OK here.",
    L"Tumon could not find adb. Install Android's platform tools (adb), then try again; or type the phone's address "
    L"to use Wi-Fi.",
    L"No phone found on USB. Connect the cable and turn on USB debugging in the phone's developer options.",
    L"The phone has not allowed this computer yet. Unlock the phone, tap Allow on the USB debugging question, then "
    L"try again.",
    L"More than one phone is connected over USB. Leave only the one to use connected, then try again.",
    L"The USB connection could not be set up. Check the cable and USB debugging, then try again.",

    L"Network camera: %ls",
    L"Saved &cameras:",
    L"No saved cameras yet",
    L"Save as &new...",
    L"&Delete",
    L"Save network camera",
    L"&Name for this camera:",
    L"Delete the saved camera \"%ls\"?",
    L"Camera %d",
    L"Choose a saved camera to fill in its settings. Changes, new and deleted cameras are kept when you press OK. "
    L"Each saved camera is also in the Video source list.",
    L"The network camera refused the user name or password. Tumon does not try again by itself, as that could lock "
    L"the camera account: correct it in Network camera settings, or press Stop and then Start.",
    L"The network camera answered, but has no video at this address. Check the path after the port (for example "
    L"/stream1) in the camera's manual or app.",
    L"The network camera cannot be reached. Tumon will try again. Check that the camera is on, the address, and that "
    L"the camera is on the same network.",
    L"Phone camera",
    L"Phone ca&mera:",
    L"Back camera",
    L"Front camera",
    L"&Zoom:",
    L"&Light",
    L"Automatic &focus",
    L"Focus by &hand (far to near):",
    L"E&xposure:",
    L"&White balance:",
    {L"Automatic", L"Light bulb", L"Fluorescent", L"Daylight", L"Cloudy"},
};

inline const Strings kIndonesian = {
    L"Sumber &video",
    L"Muat &ulang daftar",
    L"&Mulai",
    L"&Hentikan",
    L"S&tatus:",
    L"Langsung &kirim saat Tumon dibuka",
    L"Buka Tumon saat saya masuk ke &Windows",
    L"&Bahasa:",
    L"Sama dengan Windows",
    L"K&eluar",
    L"&Buka Tumon",
    L"K&eluar",
    L"Tumon masih berjalan",
    L"Tumon ada di area notifikasi. Buka dari sana, atau pilih Keluar untuk menghentikannya.",

    L"Berhenti. Tekan Mulai untuk mengirim video Anda ke TeamTalk.",
    L"Siap. Kamera Anda menyala saat ada aplikasi (misalnya TeamTalk) memakai Tumon Camera.",
    L"Mengirim %s pada %ux%u.",
    L" Sekitar %.0f gambar per detik.",
    L"Kamera tidak dapat dipakai (kesalahan 0x%08X). Tumon akan mencoba lagi. Periksa Pengaturan Windows, Privasi, "
    L"Kamera, dan tutup aplikasi lain yang memakai kamera ini.",
    L"Kamera yang dipilih tidak tersambung. Tumon sedang mencarinya.",
    L"Program Tumon lain sudah mengirim kamera. Tutup dulu program itu.",
    L"Tumon Camera belum terpasang di PC ini. Jalankan lagi pemasang Tumon.",
    L"Sumber video tidak ditemukan. Sambungkan kamera, lalu pilih Muat ulang daftar.",

    L"Pratinjau",
    L"Tampilkan prat&injau",
    L"Tekan Mulai untuk melihat gambarnya.",
    L"Pratinjau dimatikan.",
    L"Menunggu gambar...",
    L"Pratinjau %s",
    L"%s menyala pada %ux%u untuk pratinjau. Belum ada aplikasi yang memakai Tumon Camera.",

    L"Layar %d, utama (%dx%d)",
    L"Layar %d (%dx%d)",
    L"Jendela: %s",
    L"Siap. Berbagi dimulai saat ada aplikasi (misalnya TeamTalk) memakai Tumon Camera.",
    L"Layar atau jendela tidak dapat ditangkap (kesalahan 0x%08X). Tumon akan mencoba lagi.",
    L"Jendela yang dipilih sudah ditutup. Pilih sumber lain lalu tekan Mulai.",
    L"Jendela yang dibagikan sedang diminimalkan, jadi gambarnya tidak berubah. Tampilkan lagi jendelanya.",
    L"Sumber diganti dan pengiriman dihentikan. Tekan Mulai untuk membagikan sumber baru.",

    L"Kamera jaringan (RTSP)",
    L"Pe&ngaturan kamera jaringan...",
    L"Kamera jaringan",
    L"&Alamat (misalnya rtsp://192.168.1.20:554/stream1):",
    L"Nama peng&guna kamera:",
    L"Kata &sandi kamera:",
    L"Pakai akun milik kamera. Kata sandi disimpan terenkripsi untuk pengguna Windows Anda. "
    L"Video jaringan dibaca dengan FFmpeg (LGPL 2.1 atau lebih baru).",
    L"Batal",
    L"Alamat harus diawali rtsp:// dan tidak boleh berisi nama pengguna atau kata sandi. Isikan di kotaknya masing-masing.",
    L"Menghubungi kamera jaringan...",
    L"Kamera jaringan tidak dapat dihubungi, atau menolak nama pengguna atau kata sandi. Tumon akan mencoba lagi. "
    L"Periksa alamat, akun kamera, dan pastikan kamera ada di jaringan yang sama.",

    L"Kamera virtual untuk TeamTalk",
    L"Video",
    L"Pengaturan",
    L"Tentang",
    L"Umum",
    L"Latar belakang dan mulai otomatis",
    L"Menutup jendela menyembunyikan Tumon di area notifikasi.",
    L"Sumber &video",
    L"Penga&turan...",
    L"Berhenti",
    L"Siap",
    L"Mengirim",
    L"Hanya pratinjau",
    L"Bermasalah",
    L"T&entang Tumon:",
    L"Tumon %hs\r\nKamera virtual untuk Windows 11 yang bisa dipakai TeamTalk.\r\nOleh SkillsHUB Electronics. "
    L"Kode sumber berlisensi MIT.",
    L"FFmpeg (LGPL 2.1 atau lebih baru) disertakan untuk kamera jaringan.",
    L"Keyboard:\r\nAlt dan huruf bergaris bawah memilih kontrol.\r\nCtrl+Tab dan Ctrl+Shift+Tab pindah tab."
    L"\r\nF5 memuat ulang daftar sumber.\r\nEsc menyembunyikan jendela.",
    L"Halaman &rilis",
    L"Kebijakan &privasi",
    L"&Lisensi pihak ketiga",
    L"Panduan",
    L"Langkah %d",
    {L"Di TeamTalk buka Preferences, lalu Video Capture.",
     L"Video Capture Device: Tumon Camera.",
     L"Video Resolution: 640x480, FPS 30. Image Format: YUY2.",
     L"Aktifkan transmisi video di TeamTalk, dan tekan Mulai di Tumon."},
    L"Jika Tumon Camera tidak ada atau hanya menampilkan logo:",
    L"Tidak ada di daftar: tutup TeamTalk sepenuhnya, lalu buka lagi.\r\n\r\n"
    L"Ada kamera ditambah atau dicabut: pilih lagi Tumon Camera, karena TeamTalk mengingat urutannya di daftar.\r\n\r\n"
    L"Hanya logo yang tampil: tekan Mulai di Tumon dan periksa status di bagian bawah.",
    L"Halaman pemecahan m&asalah",
    L"Tema:",
    L"Terang",
    L"Gelap",
    L"Sistem",

    L"Presentasi",
    L"&Tampilkan kamera saya di pojok",
    L"K&amera di pojok:",
    L"Pojok:",
    {L"Kiri atas", L"Kanan atas", L"Kiri bawah", L"Kanan bawah"},
    L"Ukuran:",
    {L"Kecil", L"Sedang", L"Besar"},
    L"Pilih layar atau jendela yang dipresentasikan di Sumber video di atas, lalu tekan Mulai.",
    L"Sumber video yang dipilih adalah kamera, jadi tidak ada gambar kecil. Pilih layar atau jendela di atas.",
    L" Kamera Anda ada di pojok %s.",
    L" Kamera kecil tidak dapat dipakai, jadi hanya gambar utama yang dikirim.",
    L"Kamera",

    L"Pembaruan",
    L"&Periksa pembaruan saat Tumon dibuka",
    L"Mati kecuali Anda nyalakan. Pemeriksaan menanyakan rilis terbaru ke github.com; tidak ada yang diunduh sendiri.",
    L"Periksa sekaran&g",
    L"Memeriksa versi yang lebih baru...",
    L"Tumon %1 adalah versi terbaru.",
    L"Pembaruan tidak dapat diperiksa. Periksa sambungan internet lalu coba lagi.",
    L"Pembaruan Tumon",
    L"Tumon %1 tersedia. Anda memakai %2.",
    L"&Unduh",
    L"&Lewati versi ini",
    L"&Nanti saja",

    L"Efek",
    L"&Cermin",
    L"&Balik atas-bawah",
    L"Putar:",
    {L"Zoom", L"Geser kiri atau kanan", L"Geser atas atau bawah", L"Kecerahan", L"Kontras", L"Kehangatan warna"},
    L"Terangkan ruangan &gelap",
    L"Nama di vide&o:",
    L"Setel ulang e&fek",
    L"Ini mengubah gambar kamera, seperti yang dilihat orang lain. Hanya nama yang juga tampil di layar.",
    L"Je&da video",
    L"Lanjutkan vi&deo",
    L"Video dijeda: orang lain melihat gambar diam, dan kamera atau layar Anda tidak dibaca.",
    L"Dijeda",
    L"Video dijeda",

    L"&Latar:",
    {L"Tanpa perubahan", L"Blur ringan", L"Blur kuat", L"Warna biru tua", L"Warna abu-abu", L"Warna hijau",
     L"Warna putih", L"Gambar saya"},
    L"Pilih g&ambar...",
    L"Gambar (*.png *.jpg *.jpeg *.bmp)",
    L" Gambar tidak dapat dibaca, jadi latar diburamkan. Pilih gambar di tab Efek.",
    L" Orangnya tidak dapat ditemukan, jadi seluruh gambar kamera diburamkan.",
    L"Hapus &latar saya",
    L" Orangnya tidak dapat ditemukan, jadi kamera Anda tidak ditampilkan.",

    L"Periksa &posisi saya",
    L"&Beri tahu terus",
    {L"Gambarnya sangat gelap. Nyalakan lampu.", L"Wajah tidak ditemukan. Hadapkan wajah ke kamera.",
     L"Geser ke kiri Anda.", L"Geser ke kanan Anda.", L"Naikkan posisi wajah, atau tundukkan kamera.",
     L"Turunkan posisi wajah, atau dongakkan kamera.", L"Dekatkan wajah ke kamera.", L"Jauhkan wajah dari kamera.",
     L"Posisi Anda sudah baik.", L"Posisi tidak dapat diperiksa di PC ini."},
    L" Ada %d wajah; ini tentang yang terbesar.",
    L"Memeriksa posisi Anda...",
    L"Tekan Mulai dulu, lalu periksa posisi Anda.",
    L"Video sedang dijeda. Lanjutkan dulu untuk memeriksa posisi.",
    L"Petunjuk posisi bekerja bila sumber videonya kamera atau kamera jaringan.",
    L"Petunjuk muncul selama kamera menyala: tampilkan pratinjau, atau mulai video di TeamTalk.",

    L"Kamera HP (aplikasi Tumon)",
    L"Pe&ngaturan kamera HP...",
    L"Kamera HP",
    L"&Alamat HP, seperti yang tertera di aplikasi Tumon di HP (misalnya 192.168.1.23):",
    L"&Kode pasangan (enam angka yang tampil di HP):",
    L"Lewat USB: nyalakan tethering USB di HP lalu ketik alamat yang tertera di aplikasi HP, atau jalankan "
    L"adb forward tcp:47810 tcp:47810 lalu ketik 127.0.0.1. Kode disimpan terenkripsi untuk pengguna Windows Anda. "
    L"Video antara HP dan PC ini dienkripsi (TLS).",
    L"Ketik alamat HP seperti yang tertera di aplikasi HP, misalnya 192.168.1.23 atau 192.168.1.23:47810.",
    L"Kodenya adalah enam angka yang tampil di aplikasi Tumon di HP.",
    L"Menghubungi HP... Bila belum, tekan Mulai di aplikasi Tumon di HP.",
    L"HP tidak dapat dihubungi. Tumon akan mencoba lagi. Pastikan aplikasi Tumon di HP sudah dimulai, HP dan PC ini "
    L"ada di jaringan yang sama (atau kabel USB tersambung), dan alamatnya benar.",
    L"HP menolak kodenya, jadi Tumon berhenti mencoba. Buka Pengaturan kamera HP, ketik enam angka yang tampil di HP, "
    L"lalu tekan OK.",
    L"HP sedang mengirim ke komputer lain. Hentikan dulu di sana; Tumon akan mencoba lagi.",
    L"&Cari HP",
    L"HP yang &ditemukan:",
    L"Mencari HP di jaringan ini...",
    L"HP ditemukan: %d. Pilih salah satu untuk memakai alamatnya.",
    L"Tidak ada HP yang ditemukan. Tekan Mulai di aplikasi Tumon di HP dan pastikan keduanya di jaringan yang sama, "
    L"atau ketik alamatnya.",
    L"&Lupakan HP yang dipasangkan",
    L"Sudah dipasangkan: Tumon hanya tersambung ke HP yang dipasangkan, dan videonya dienkripsi. Untuk memakai HP lain, "
    L"atau setelah aplikasi HP dipasang ulang, lupakan HP yang dipasangkan.",
    L"Ini bukan HP yang dipasangkan dengan Tumon (atau aplikasinya dipasang ulang), jadi Tumon tidak tersambung. Bila "
    L"ini HP Anda, buka Pengaturan kamera HP, tekan Lupakan HP yang dipasangkan, lalu OK.",
    L"Sambung lewat &USB",
    L"Menyiapkan sambungan USB...",
    L"USB siap: alamatnya sekarang 127.0.0.1. Tekan Mulai di aplikasi Tumon di HP, lalu OK di sini.",
    L"Tumon tidak menemukan adb. Pasang platform tools Android (adb), lalu coba lagi; atau ketik alamat HP untuk "
    L"memakai Wi-Fi.",
    L"Tidak ada HP di USB. Sambungkan kabelnya dan nyalakan debugging USB di opsi pengembang HP.",
    L"HP belum mengizinkan komputer ini. Buka kunci HP, ketuk Izinkan pada pertanyaan debugging USB, lalu coba lagi.",
    L"Lebih dari satu HP tersambung lewat USB. Sambungkan hanya HP yang akan dipakai, lalu coba lagi.",
    L"Sambungan USB tidak bisa disiapkan. Periksa kabel dan debugging USB, lalu coba lagi.",

    L"Kamera jaringan: %ls",
    L"Kamera &tersimpan:",
    L"Belum ada kamera tersimpan",
    L"Simpan sebagai &baru...",
    L"&Hapus",
    L"Simpan kamera jaringan",
    L"&Nama kamera ini:",
    L"Hapus kamera tersimpan \"%ls\"?",
    L"Kamera %d",
    L"Pilih kamera tersimpan untuk mengisi pengaturannya. Perubahan, kamera baru, dan kamera yang dihapus disimpan "
    L"saat Anda menekan OK. Setiap kamera tersimpan juga ada di daftar Sumber video.",
    L"Kamera jaringan menolak nama pengguna atau kata sandi. Tumon tidak mencoba lagi sendiri, karena bisa mengunci "
    L"akun kamera: perbaiki di Pengaturan kamera jaringan, atau tekan Hentikan lalu Mulai.",
    L"Kamera jaringan menjawab, tetapi tidak ada video di alamat ini. Periksa bagian setelah port (misalnya /stream1) "
    L"di buku panduan atau aplikasi kamera.",
    L"Kamera jaringan tidak dapat dihubungi. Tumon akan mencoba lagi. Periksa bahwa kamera menyala, alamatnya, dan "
    L"bahwa kamera ada di jaringan yang sama.",
    L"Kamera HP",
    L"&Kamera HP:",
    L"Kamera belakang",
    L"Kamera depan",
    L"Pe&rbesar (zoom):",
    L"&Lampu",
    L"Fokus &otomatis",
    L"Fokus manu&al (jauh ke dekat):",
    L"Ek&sposur:",
    L"Keseimbangan putih (&white balance):",
    {L"Otomatis", L"Lampu pijar", L"Lampu neon", L"Siang hari", L"Berawan"},
};

}  // namespace tumon
