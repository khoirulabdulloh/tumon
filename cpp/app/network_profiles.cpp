#include "network_profiles.h"

#include <cwctype>

namespace tumon {

namespace {

std::wstring Trim(const std::wstring& text) {
    size_t begin = 0, end = text.size();
    while (begin < end && std::iswspace(text[begin])) ++begin;
    while (end > begin && std::iswspace(text[end - 1])) --end;
    return text.substr(begin, end - begin);
}

bool SameName(const std::wstring& a, const std::wstring& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::towlower(a[i]) != std::towlower(b[i])) return false;
    }
    return true;
}

bool Taken(const std::vector<NetworkProfile>& profiles, const std::wstring& name) {
    for (const NetworkProfile& profile : profiles) {
        if (SameName(profile.name, name)) return true;
    }
    return false;
}

}  // namespace

std::wstring HostOfAddress(const std::wstring& address) {
    const size_t scheme = address.find(L"://");
    size_t begin = scheme == std::wstring::npos ? 0 : scheme + 3;
    size_t end = address.find_first_of(L"/?#", begin);
    if (end == std::wstring::npos) end = address.size();
    std::wstring authority = address.substr(begin, end - begin);
    const size_t at = authority.rfind(L'@');  // never expected (credentials are kept apart), but never shown either
    if (at != std::wstring::npos) authority = authority.substr(at + 1);
    if (!authority.empty() && authority[0] == L'[') {
        const size_t close = authority.find(L']');
        return close == std::wstring::npos ? L"" : authority.substr(0, close + 1);
    }
    return authority.substr(0, authority.find(L':'));
}

std::wstring UniqueProfileName(const std::vector<NetworkProfile>& profiles, const std::wstring& wanted,
                               const std::wstring& fallback) {
    std::wstring base = Trim(wanted);
    if (base.empty()) base = Trim(fallback);
    if (!Taken(profiles, base)) return base;
    for (int number = 2;; ++number) {
        std::wstring name = base + L" (" + std::to_wstring(number) + L")";
        if (!Taken(profiles, name)) return name;
    }
}

int ClampChosen(int chosen, std::size_t count) {
    if (count == 0) return -1;
    if (chosen < 0) return 0;
    if (static_cast<std::size_t>(chosen) >= count) return static_cast<int>(count) - 1;
    return chosen;
}

bool MigrateSingleNetworkCamera(std::vector<NetworkProfile>* profiles, int* chosen, const std::wstring& address,
                                const std::wstring& user, const std::wstring& password, const std::wstring& fallback) {
    if (!profiles->empty() || Trim(address).empty()) return false;
    profiles->push_back({UniqueProfileName(*profiles, HostOfAddress(address), fallback), address, user, password});
    *chosen = 0;
    return true;
}

int RemoveProfile(std::vector<NetworkProfile>* profiles, int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= profiles->size()) return ClampChosen(index, profiles->size());
    profiles->erase(profiles->begin() + index);
    return ClampChosen(index, profiles->size());
}

}  // namespace tumon
