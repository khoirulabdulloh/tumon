// Saved network cameras ("profiles"): a name, the address and the camera account. Only the list logic is here, with
// no Windows, Qt or registry code, so it can be unit-tested; settings.cpp stores the list.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace tumon {

struct NetworkProfile {
    std::wstring name;
    std::wstring address;   // rtsp://host:port/path, without credentials
    std::wstring user;
    std::wstring password;  // stored encrypted (DPAPI), like every camera password

    bool operator==(const NetworkProfile& other) const {
        return name == other.name && address == other.address && user == other.user && password == other.password;
    }
};

// Not more than this many are stored.
constexpr int kMaxNetworkProfiles = 50;

// The host part of "rtsp://host[:port]/path" ("[v6]" keeps its brackets), or "" when there is none.
std::wstring HostOfAddress(const std::wstring& address);

// `wanted` without spaces around it, made different from every name in the list (case ignored) by adding " (2)",
// " (3)" and so on. `fallback` is used when `wanted` is blank.
std::wstring UniqueProfileName(const std::vector<NetworkProfile>& profiles, const std::wstring& wanted,
                               const std::wstring& fallback);

// The chosen index made valid for a list of `count`: -1 for an empty list, otherwise within 0..count-1.
int ClampChosen(int chosen, std::size_t count);

// Turns the single network camera of Tumon 0.9 and earlier into the first profile, so nothing is lost. Does nothing
// (returns false) when there are profiles already or no address was saved. The name is the camera's host, or
// `fallback`.
bool MigrateSingleNetworkCamera(std::vector<NetworkProfile>* profiles, int* chosen, const std::wstring& address,
                                const std::wstring& user, const std::wstring& password, const std::wstring& fallback);

// Removes profile `index` and returns the profile to choose next: the one that took its place, else the one before.
int RemoveProfile(std::vector<NetworkProfile>* profiles, int index);

}  // namespace tumon
