// The Alt + letter shortcuts that can be on screen together must differ, in both languages.
#include <cstdio>
#include <cwctype>
#include <map>
#include <vector>

#include "../app/strings.h"

namespace {

int g_failures = 0;

wchar_t Mnemonic(const wchar_t* text) {
    for (; *text; ++text) {
        if (*text != L'&') continue;
        if (text[1] == L'&') {
            ++text;
            continue;
        }
        return static_cast<wchar_t>(std::towlower(text[1]));
    }
    return 0;
}

void CheckPage(const char* language, const char* page, const std::vector<const wchar_t*>& texts) {
    std::map<wchar_t, const wchar_t*> used;
    for (const wchar_t* text : texts) {
        const wchar_t letter = Mnemonic(text);
        if (!letter) {
            std::printf("FAIL: %s, %s page: no shortcut in \"%ls\"\n", language, page, text);
            ++g_failures;
        } else if (used.count(letter)) {
            std::printf("FAIL: %s, %s page: Alt+%lc is both \"%ls\" and \"%ls\"\n", language, page,
                        static_cast<wint_t>(letter), used[letter], text);
            ++g_failures;
        } else {
            used[letter] = text;
        }
    }
}

void CheckLanguage(const char* language, const tumon::Strings& t) {
    // The source card is above every page; its Start button reads Stop while sending. Both states are checked.
    for (const wchar_t* start : {t.start, t.stop}) for (const wchar_t* pause : {t.pause, t.resume}) {
        auto page = [&](const char* name, std::vector<const wchar_t*> own) {
            own.insert(own.end(), {t.cameraLabel, t.networkButton, t.refresh, start, pause});
            CheckPage(language, name, own);
        };
        page("Video", {t.showPreview, t.positionCheck, t.positionKeep, t.phoneControlCamera, t.phoneControlZoom,
                       t.phoneControlTorch, t.phoneControlAutofocus, t.phoneControlFocus, t.phoneControlExposure,
                       t.phoneControlWhiteBalance});
        page("Presentation", {t.insetEnable, t.insetCameraLabel, t.insetCutout});
        page("Effects", {t.mirror, t.flip, t.lowLight, t.nameLabel, t.resetEffects, t.backgroundLabel, t.choosePicture});
        page("Guide", {t.troubleButton});
        page("Settings", {t.languageLabel, t.autoStart, t.runAtLogin, t.checkUpdates, t.checkNow, t.exitButton});
        page("About", {t.aboutLabel, t.releasesButton, t.privacyButton, t.noticesButton});
    }
    CheckPage(language, "network dialog", {t.networkProfileLabel, t.networkSaveNew, t.networkDelete, t.networkAddress,
                                         t.networkUser, t.networkPassword});
    CheckPage(language, "phone dialog", {t.phoneAddress, t.phoneCode, t.phoneFind, t.phoneUsb, t.phoneFoundLabel, t.phoneForget});
    // The phone and network settings are one button whose text follows the chosen source.
    if (Mnemonic(t.phoneButton) != Mnemonic(t.networkButton)) {
        std::printf("FAIL: %s: the phone and network settings button need the same shortcut\n", language);
        ++g_failures;
    }
    CheckPage(language, "update dialog", {t.updateDownload, t.updateSkip, t.updateLater});
}

}  // namespace

int main() {
    CheckLanguage("English", tumon::kEnglish);
    CheckLanguage("Indonesian", tumon::kIndonesian);
    if (g_failures) return 1;
    std::printf("mnemonics: ok\n");
    return 0;
}
