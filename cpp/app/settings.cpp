#include "settings.h"

#include <windows.h>

#include <dpapi.h>

#include <algorithm>
#include <vector>

namespace tumon {

namespace {

constexpr wchar_t kKey[] = L"Software\\SkillsHUB Electronics\\Tumon";
constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"Tumon";

std::wstring ReadString(HKEY key, const wchar_t* name, const std::wstring& fallback) {
    wchar_t buffer[512];
    DWORD size = sizeof(buffer);
    if (RegGetValueW(key, nullptr, name, RRF_RT_REG_SZ, nullptr, buffer, &size) != ERROR_SUCCESS) return fallback;
    return buffer;
}

bool ReadBool(HKEY key, const wchar_t* name, bool fallback) {
    DWORD value = 0, size = sizeof(value);
    if (RegGetValueW(key, nullptr, name, RRF_RT_REG_DWORD, nullptr, &value, &size) != ERROR_SUCCESS) return fallback;
    return value != 0;
}

int ReadNumber(HKEY key, const wchar_t* name, int fallback, int largest) {
    DWORD value = 0, size = sizeof(value);
    if (RegGetValueW(key, nullptr, name, RRF_RT_REG_DWORD, nullptr, &value, &size) != ERROR_SUCCESS) return fallback;
    return value <= static_cast<DWORD>(largest) ? static_cast<int>(value) : fallback;
}

void WriteNumber(HKEY key, const wchar_t* name, int value) {
    const DWORD d = static_cast<DWORD>(value);
    RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&d), sizeof(d));
}

void WriteString(HKEY key, const wchar_t* name, const std::wstring& value) {
    RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                   static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
}

void WriteBool(HKEY key, const wchar_t* name, bool value) {
    const DWORD d = value ? 1 : 0;
    RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&d), sizeof(d));
}

// The password is encrypted with Windows' data protection: only this Windows user on this PC can read it back.
std::wstring ReadSecret(HKEY key, const wchar_t* name) {
    DWORD size = 0;
    if (RegGetValueW(key, nullptr, name, RRF_RT_REG_BINARY, nullptr, nullptr, &size) != ERROR_SUCCESS || size == 0) return L"";
    std::vector<BYTE> stored(size);
    if (RegGetValueW(key, nullptr, name, RRF_RT_REG_BINARY, nullptr, stored.data(), &size) != ERROR_SUCCESS) return L"";
    DATA_BLOB in{size, stored.data()};
    DATA_BLOB out{};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return L"";
    std::wstring secret(reinterpret_cast<const wchar_t*>(out.pbData), out.cbData / sizeof(wchar_t));
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return secret;
}

void WriteSecret(HKEY key, const wchar_t* name, const std::wstring& secret) {
    if (secret.empty()) {
        RegDeleteValueW(key, name);
        return;
    }
    DATA_BLOB in{static_cast<DWORD>(secret.size() * sizeof(wchar_t)), reinterpret_cast<BYTE*>(const_cast<wchar_t*>(secret.data()))};
    DATA_BLOB out{};
    if (!CryptProtectData(&in, L"Tumon network camera", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return;
    RegSetValueExW(key, name, 0, REG_BINARY, out.pbData, out.cbData);
    LocalFree(out.pbData);
}

// -100..100 is stored as 0..200.
int ReadSigned(HKEY key, const wchar_t* name) { return ReadNumber(key, name, 100, 200) - 100; }
void WriteSigned(HKEY key, const wchar_t* name, int value) { WriteNumber(key, name, value + 100); }

// Saved network cameras: "NetworkProfiles" holds how many, "NetworkProfileN..." each one, "NetworkProfile" the
// chosen one. Tumon 0.9 and earlier kept a single camera in NetworkAddress, NetworkUser and NetworkPassword.
constexpr wchar_t kProfileCount[] = L"NetworkProfiles";
constexpr wchar_t kProfileChosen[] = L"NetworkProfile";

std::wstring ProfileValue(int index, const wchar_t* part) {
    return L"NetworkProfile" + std::to_wstring(index) + part;
}

void ReadNetworkProfiles(HKEY key, Settings* s) {
    DWORD count = 0, size = sizeof(count);
    if (RegGetValueW(key, nullptr, kProfileCount, RRF_RT_REG_DWORD, nullptr, &count, &size) != ERROR_SUCCESS) {
        // No list yet: the single camera of earlier versions becomes the first profile, password included.
        MigrateSingleNetworkCamera(&s->networkProfiles, &s->networkProfile, ReadString(key, L"NetworkAddress", L""),
                                   ReadString(key, L"NetworkUser", L""), ReadSecret(key, L"NetworkPassword"),
                                   L"Camera 1");
        return;
    }
    if (count > kMaxNetworkProfiles) count = kMaxNetworkProfiles;
    for (int i = 0; i < static_cast<int>(count); ++i) {
        NetworkProfile profile;
        profile.name = ReadString(key, ProfileValue(i, L"Name").c_str(), L"");
        profile.address = ReadString(key, ProfileValue(i, L"Address").c_str(), L"");
        profile.user = ReadString(key, ProfileValue(i, L"User").c_str(), L"");
        profile.password = ReadSecret(key, ProfileValue(i, L"Password").c_str());
        if (profile.name.empty()) profile.name = UniqueProfileName(s->networkProfiles, HostOfAddress(profile.address), L"Camera 1");
        s->networkProfiles.push_back(std::move(profile));
    }
    s->networkProfile = ClampChosen(ReadNumber(key, kProfileChosen, 0, kMaxNetworkProfiles - 1), s->networkProfiles.size());
}

void WriteNetworkProfiles(HKEY key, const Settings& s) {
    DWORD before = 0, size = sizeof(before);
    if (RegGetValueW(key, nullptr, kProfileCount, RRF_RT_REG_DWORD, nullptr, &before, &size) != ERROR_SUCCESS) before = 0;
    const int count = static_cast<int>(std::min<size_t>(s.networkProfiles.size(), kMaxNetworkProfiles));
    for (int i = 0; i < count; ++i) {
        const NetworkProfile& profile = s.networkProfiles[i];
        WriteString(key, ProfileValue(i, L"Name").c_str(), profile.name);
        WriteString(key, ProfileValue(i, L"Address").c_str(), profile.address);
        WriteString(key, ProfileValue(i, L"User").c_str(), profile.user);
        WriteSecret(key, ProfileValue(i, L"Password").c_str(), profile.password);
    }
    for (int i = count; i < static_cast<int>(std::min<DWORD>(before, kMaxNetworkProfiles)); ++i) {  // deleted ones
        for (const wchar_t* part : {L"Name", L"Address", L"User", L"Password"}) RegDeleteValueW(key, ProfileValue(i, part).c_str());
    }
    WriteNumber(key, kProfileCount, count);
    WriteNumber(key, kProfileChosen, s.networkProfile < 0 ? 0 : s.networkProfile);
    // The chosen camera is also kept where earlier versions look, so going back to one loses nothing.
    const NetworkProfile* chosen = ChosenNetworkProfile(s);
    WriteString(key, L"NetworkAddress", chosen ? chosen->address : L"");
    WriteString(key, L"NetworkUser", chosen ? chosen->user : L"");
    WriteSecret(key, L"NetworkPassword", chosen ? chosen->password : L"");
}

}  // namespace

Settings LoadSettings() {
    Settings s;
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kKey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return s;
    s.camera = ReadString(key, L"Camera", s.camera);
    s.screen = ReadString(key, L"Screen", s.screen);
    s.useNetwork = ReadBool(key, L"UseNetwork", s.useNetwork);
    ReadNetworkProfiles(key, &s);
    s.usePhone = ReadBool(key, L"UsePhone", s.usePhone);
    s.phoneAddress = ReadString(key, L"PhoneAddress", s.phoneAddress);
    s.phoneCode = ReadSecret(key, L"PhoneCode");
    s.phonePin = ReadString(key, L"PhonePin", s.phonePin);
    s.startSendingOnOpen = ReadBool(key, L"StartSendingOnOpen", s.startSendingOnOpen);
    s.language = ReadString(key, L"Language", s.language);
    s.theme = ReadString(key, L"Theme", s.theme);
    s.trayHintShown = ReadBool(key, L"TrayHintShown", s.trayHintShown);
    s.showPreview = ReadBool(key, L"ShowPreview", s.showPreview);
    s.positionHints = ReadBool(key, L"PositionHints", s.positionHints);
    s.presentation = ReadBool(key, L"Presentation", s.presentation);
    s.insetCamera = ReadString(key, L"InsetCamera", s.insetCamera);
    s.insetCutout = ReadBool(key, L"InsetCutout", s.insetCutout);
    s.insetCorner = ReadNumber(key, L"InsetCorner", s.insetCorner, 3);
    s.insetSize = ReadNumber(key, L"InsetSize", s.insetSize, 2);
    s.checkUpdates = ReadBool(key, L"CheckUpdates", s.checkUpdates);
    s.skippedVersion = ReadString(key, L"SkippedVersion", s.skippedVersion);
    s.effects.mirror = ReadBool(key, L"Mirror", false);
    s.effects.flip = ReadBool(key, L"Flip", false);
    s.effects.rotate = ReadNumber(key, L"Rotate", 0, 3) * 90;
    s.effects.zoom = ReadNumber(key, L"Zoom", 100, 300);
    if (s.effects.zoom < 100) s.effects.zoom = 100;
    s.effects.panX = ReadSigned(key, L"PanX");
    s.effects.panY = ReadSigned(key, L"PanY");
    s.effects.brightness = ReadSigned(key, L"Brightness");
    s.effects.contrast = ReadSigned(key, L"Contrast");
    s.effects.warmth = ReadSigned(key, L"Warmth");
    s.effects.lowLight = ReadBool(key, L"LowLight", false);
    s.videoLabel = ReadString(key, L"VideoLabel", s.videoLabel);
    s.background = ReadNumber(key, L"Background", s.background, 7);
    s.backgroundPicture = ReadString(key, L"BackgroundPicture", s.backgroundPicture);
    RegCloseKey(key);
    return s;
}

void SaveSettings(const Settings& s) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kKey, 0, nullptr, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, nullptr, &key, nullptr) !=
        ERROR_SUCCESS) {
        return;
    }
    WriteString(key, L"Camera", s.camera);
    WriteString(key, L"Screen", s.screen);
    WriteBool(key, L"UseNetwork", s.useNetwork);
    WriteNetworkProfiles(key, s);
    WriteBool(key, L"UsePhone", s.usePhone);
    WriteString(key, L"PhoneAddress", s.phoneAddress);
    WriteSecret(key, L"PhoneCode", s.phoneCode);
    WriteString(key, L"PhonePin", s.phonePin);
    WriteBool(key, L"StartSendingOnOpen", s.startSendingOnOpen);
    WriteString(key, L"Language", s.language);
    WriteString(key, L"Theme", s.theme);
    WriteBool(key, L"TrayHintShown", s.trayHintShown);
    WriteBool(key, L"ShowPreview", s.showPreview);
    WriteBool(key, L"PositionHints", s.positionHints);
    WriteBool(key, L"Presentation", s.presentation);
    WriteString(key, L"InsetCamera", s.insetCamera);
    WriteBool(key, L"InsetCutout", s.insetCutout);
    WriteNumber(key, L"InsetCorner", s.insetCorner);
    WriteNumber(key, L"InsetSize", s.insetSize);
    WriteBool(key, L"CheckUpdates", s.checkUpdates);
    WriteString(key, L"SkippedVersion", s.skippedVersion);
    WriteBool(key, L"Mirror", s.effects.mirror);
    WriteBool(key, L"Flip", s.effects.flip);
    WriteNumber(key, L"Rotate", s.effects.rotate / 90);
    WriteNumber(key, L"Zoom", s.effects.zoom);
    WriteSigned(key, L"PanX", s.effects.panX);
    WriteSigned(key, L"PanY", s.effects.panY);
    WriteSigned(key, L"Brightness", s.effects.brightness);
    WriteSigned(key, L"Contrast", s.effects.contrast);
    WriteSigned(key, L"Warmth", s.effects.warmth);
    WriteBool(key, L"LowLight", s.effects.lowLight);
    WriteString(key, L"VideoLabel", s.videoLabel);
    WriteNumber(key, L"Background", s.background);
    WriteString(key, L"BackgroundPicture", s.backgroundPicture);
    RegCloseKey(key);
}

bool IsRunAtLogin() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    const bool present = RegQueryValueExW(key, kRunValue, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
    RegCloseKey(key);
    return present;
}

bool SetRunAtLogin(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    LSTATUS status;
    if (enabled) {
        wchar_t path[MAX_PATH];
        const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (n == 0 || n >= MAX_PATH) {
            RegCloseKey(key);
            return false;
        }
        const std::wstring command = L"\"" + std::wstring(path) + L"\" --tray";
        status = RegSetValueExW(key, kRunValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()),
                                static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    } else {
        status = RegDeleteValueW(key, kRunValue);
        if (status == ERROR_FILE_NOT_FOUND) status = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return status == ERROR_SUCCESS;
}

}  // namespace tumon
