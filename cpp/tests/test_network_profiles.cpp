// Checks for the saved network cameras (profiles): names, the chosen one, removing, and taking over the single
// network camera of earlier versions.
#include <cstdio>
#include <string>
#include <vector>

#include "../app/network_profiles.h"

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

}  // namespace

int main() {
    using tumon::NetworkProfile;

    Check(tumon::HostOfAddress(L"rtsp://192.168.1.20:554/stream1") == L"192.168.1.20", "host with port and path");
    Check(tumon::HostOfAddress(L"rtsp://cam.local/live") == L"cam.local", "host name");
    Check(tumon::HostOfAddress(L"rtsp://cam") == L"cam", "host only");
    Check(tumon::HostOfAddress(L"rtsp://[fe80::1]:554/s") == L"[fe80::1]", "IPv6 host keeps its brackets");
    Check(tumon::HostOfAddress(L"rtsp://a:b@cam/s") == L"cam", "credentials are never part of the name");
    Check(tumon::HostOfAddress(L"rtsp:///s").empty(), "no host");
    Check(tumon::HostOfAddress(L"").empty(), "empty address");

    std::vector<NetworkProfile> list;
    Check(tumon::UniqueProfileName(list, L"  Garage  ", L"Camera") == L"Garage", "spaces around a name are dropped");
    Check(tumon::UniqueProfileName(list, L"   ", L"Camera") == L"Camera", "a blank name takes the fallback");
    list.push_back({L"Garage", L"rtsp://a/", L"", L""});
    Check(tumon::UniqueProfileName(list, L"garage", L"Camera") == L"garage (2)", "a taken name (any case) is numbered");
    list.push_back({L"garage (2)", L"rtsp://b/", L"", L""});
    Check(tumon::UniqueProfileName(list, L"Garage", L"Camera") == L"Garage (3)", "the next free number is used");
    Check(tumon::UniqueProfileName(list, L"Door", L"Camera") == L"Door", "a free name is kept");

    Check(tumon::ClampChosen(0, 0) == -1, "nothing to choose in an empty list");
    Check(tumon::ClampChosen(-1, 3) == 0, "a list with profiles always has one chosen");
    Check(tumon::ClampChosen(7, 3) == 2, "an index past the end is the last one");
    Check(tumon::ClampChosen(1, 3) == 1, "a valid index is kept");

    // Earlier versions kept one network camera; it becomes the first profile with its password.
    std::vector<NetworkProfile> migrated;
    int chosen = -1;
    Check(tumon::MigrateSingleNetworkCamera(&migrated, &chosen, L"rtsp://192.168.1.20:554/stream1", L"admin", L"secret",
                                            L"Camera 1"),
          "the old camera is taken over");
    Check(migrated.size() == 1 && chosen == 0, "it is the only profile and it is chosen");
    Check(migrated.size() == 1 && migrated[0] == NetworkProfile{L"192.168.1.20", L"rtsp://192.168.1.20:554/stream1",
                                                                L"admin", L"secret"},
          "address, account and password are kept; the name is the host");
    Check(!tumon::MigrateSingleNetworkCamera(&migrated, &chosen, L"rtsp://other/", L"", L"", L"Camera 1") &&
              migrated.size() == 1,
          "nothing is taken over once there are profiles");
    std::vector<NetworkProfile> none;
    chosen = -1;
    Check(!tumon::MigrateSingleNetworkCamera(&none, &chosen, L"  ", L"admin", L"secret", L"Camera 1") && none.empty() &&
              chosen == -1,
          "no address saved: no profile");
    Check(tumon::MigrateSingleNetworkCamera(&none, &chosen, L"rtsp:///s", L"", L"", L"Camera 1") &&
              none.size() == 1 && none[0].name == L"Camera 1",
          "no host in the address: the fallback name");

    std::vector<NetworkProfile> three = {{L"A", L"", L"", L""}, {L"B", L"", L"", L""}, {L"C", L"", L"", L""}};
    Check(tumon::RemoveProfile(&three, 1) == 1 && three.size() == 2 && three[1].name == L"C",
          "removing one chooses the one that took its place");
    Check(tumon::RemoveProfile(&three, 1) == 0 && three.size() == 1 && three[0].name == L"A",
          "removing the last chooses the one before");
    Check(tumon::RemoveProfile(&three, 5) == 0 && three.size() == 1, "a wrong index removes nothing");
    Check(tumon::RemoveProfile(&three, 0) == -1 && three.empty(), "removing the only one leaves nothing chosen");

    if (g_failures == 0) std::printf("All network profile checks passed.\n");
    return g_failures == 0 ? 0 : 1;
}
