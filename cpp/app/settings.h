// The app's settings, stored for the current Windows user (HKEY_CURRENT_USER).
#pragma once

#include <string>
#include <vector>

#include "../src/feeder/effects.h"
#include "network_profiles.h"

namespace tumon {

struct Settings {
    std::wstring camera;                 // chosen source camera (its name)
    // The chosen screen (its device name), empty when a camera is chosen. A chosen window is never remembered:
    // window titles can hold private things.
    std::wstring screen;
    bool useNetwork = false;         // a network camera is the chosen source
    // Saved network cameras, each with its own address and account; the passwords are stored encrypted (DPAPI, this
    // Windows user only). networkProfile is the chosen one: -1 only when the list is empty.
    std::vector<NetworkProfile> networkProfiles;
    int networkProfile = -1;
    bool usePhone = false;           // the Tumon phone app is the chosen source
    std::wstring phoneAddress;       // "host" or "host:port" as shown in the phone app
    std::wstring phoneCode;          // the six digits shown on the phone; stored encrypted like the password
    std::wstring phonePin;           // the paired phone's certificate fingerprint (hex), remembered at first use
    bool startSendingOnOpen = false;     // press Start automatically
    std::wstring language = L"auto";     // "auto", "en" or "id"
    std::wstring theme = L"light";       // "light", "dark" or "system"
    bool trayHintShown = false;          // the "still running" balloon was shown once
    // Presentation mode: a camera drawn into a corner of a screen, window or network picture.
    bool presentation = false;
    std::wstring insetCamera;
    bool insetCutout = false;  // show only the person, without the camera's background
    int insetCorner = 3;  // 0 top left, 1 top right, 2 bottom left, 3 bottom right
    int insetSize = 1;    // 0 small, 1 medium, 2 large
    bool showPreview = true;             // show the camera picture in the window while sending
    bool positionHints = false;          // say when the face's position changes
    bool checkUpdates = false;           // ask GitHub for a newer release when Tumon opens
    std::wstring skippedVersion;         // "X.Y.Z" the user chose not to be told about again
    Effects effects;                     // mirror, turn, zoom and colour for camera pictures
    std::wstring videoLabel;             // a name drawn on the video, or empty
    int background = 0;                  // 0 none, 1 slight blur, 2 strong blur, 3..6 a colour, 7 the picture
    std::wstring backgroundPicture;      // path of the chosen picture
};

// The chosen saved network camera with an address, or nullptr.
inline const NetworkProfile* ChosenNetworkProfile(const Settings& s) {
    if (s.networkProfile < 0 || static_cast<size_t>(s.networkProfile) >= s.networkProfiles.size()) return nullptr;
    const NetworkProfile& profile = s.networkProfiles[s.networkProfile];
    return profile.address.empty() ? nullptr : &profile;
}

Settings LoadSettings();
void SaveSettings(const Settings& settings);

bool IsRunAtLogin();
bool SetRunAtLogin(bool enabled);  // HKCU\...\CurrentVersion\Run; returns false if it could not be changed

}  // namespace tumon
