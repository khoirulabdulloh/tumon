// Finds Tumon phones on the local network: the phone app announces itself with DNS-SD over mDNS while Start is on
// (kPhoneServiceType). Uses the DNS-SD functions of Windows (windns.h, Windows 10 1903 and later).
#pragma once

#include <string>
#include <vector>

namespace tumon {

struct FoundPhone {
    std::string name;     // as the phone calls itself, UTF-8
    std::string address;  // what to type into Tumon: "192.168.1.23" or "192.168.1.23:5000"
};

// Listens for about `milliseconds` and then looks up each phone heard. Blocks: call it from a worker thread.
// Returns the phones found, without duplicates; empty if there are none or mDNS is not available.
std::vector<FoundPhone> FindPhones(int milliseconds);

}  // namespace tumon
