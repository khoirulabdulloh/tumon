// The phone over a USB cable: Android's adb forwards a port on this computer to the phone app's port, and Tumon then
// connects to 127.0.0.1 (docs/phone-protocol.md). Needs adb (Android platform tools) and USB debugging on the phone.
#pragma once

#include <cstdint>
#include <string>

#include "phone_protocol.h"

namespace tumon {

// Where adb.exe is: on PATH, or in the Android SDK (ANDROID_HOME, ANDROID_SDK_ROOT, %LOCALAPPDATA%\Android\Sdk).
// Empty if it is not found.
std::wstring FindAdb();

struct UsbForward {
    bool adbFound = false;
    AdbOutcome outcome = AdbOutcome::Failed;
    std::string output;   // what adb printed, for the log
    std::string address;  // what to connect to when outcome is Ok: "127.0.0.1" or "127.0.0.1:PORT"
};

// Runs "adb forward tcp:PORT tcp:PORT". Blocks for up to about 20 seconds (adb may start its server first): call it
// from a worker thread. The forwarding lasts until the cable is pulled or adb's server stops.
UsbForward ForwardPhoneOverUsb(uint16_t port = kPhoneDefaultPort);

}  // namespace tumon
