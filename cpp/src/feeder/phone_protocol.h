// The wire format between the Tumon phone app and Tumon on the laptop (docs/phone-protocol.md, ADR 0008).
// No Windows or FFmpeg headers, so it can be unit-tested anywhere.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace tumon {

constexpr uint16_t kPhoneDefaultPort = 47810;
// The DNS-SD service type the phone app announces on the local network (mDNS) while Start is on.
constexpr const char* kPhoneServiceType = "_tumon-camera._tcp";
constexpr size_t kPhoneCodeLength = 6;
constexpr size_t kPhoneHelloSize = 16;
constexpr size_t kPhoneReplySize = 14;
constexpr size_t kPhonePacketHeaderSize = 13;
constexpr uint32_t kPhoneMaxPacket = 4u << 20;  // one coded picture; more is a broken or hostile stream
// Protocol versions: 3 adds the phone's camera controls; 2 is the same without them (phone apps of 0.9.x). Tumon asks
// for 3 and, if the phone closes the connection without an answer (an older app), tries 2.
constexpr uint8_t kPhoneVersion = 3;
constexpr uint8_t kPhoneOldVersion = 2;
constexpr size_t kPhoneSetSize = 6;          // one control change, laptop to phone (version 3)
constexpr size_t kPhoneControlEntrySize = 13;
constexpr size_t kPhoneMaxControls = 32;

enum class PhoneReplyStatus : uint8_t {
    Ok = 0,
    WrongCode = 1,
    Busy = 2,    // another laptop is connected
    Locked = 3,  // too many wrong codes: the phone waits before it accepts another try
};

struct PhoneReply {
    PhoneReplyStatus status = PhoneReplyStatus::WrongCode;
    uint16_t width = 0;  // what the phone is sending, for information; the decoder reads the real size
    uint16_t height = 0;
};

// Flags of a packet.
constexpr uint8_t kPhoneConfig = 1;    // H.264 parameter sets (SPS, PPS), Annex B
constexpr uint8_t kPhoneKeyFrame = 2;  // a picture that can be decoded on its own
constexpr uint8_t kPhoneControls = 4;  // not a picture: the phone's camera controls (version 3)

// The phone's camera controls (version 3). Values are whole numbers in the range the phone gives.
enum class PhoneControlId : uint8_t {
    Camera = 1,        // 0 back, 1 front
    Zoom = 2,          // percent: 100 is no zoom
    Torch = 3,         // 0 off, 1 on
    Autofocus = 4,     // 0 off (Focus applies), 1 on
    Focus = 5,         // 0 far (infinity) to 100 the nearest the lens can focus
    Exposure = 6,      // exposure compensation steps, 0 normal
    WhiteBalance = 7,  // 0 automatic, 1 incandescent, 2 fluorescent, 3 daylight, 4 cloudy
};

struct PhoneControl {
    PhoneControlId id = PhoneControlId::Camera;
    int32_t minimum = 0;
    int32_t maximum = 0;
    int32_t value = 0;
    bool operator==(const PhoneControl& o) const {
        return id == o.id && minimum == o.minimum && maximum == o.maximum && value == o.value;
    }
};

struct PhonePacket {
    uint8_t flags = 0;
    uint64_t timestampUs = 0;
    std::vector<uint8_t> payload;  // H.264 Annex B; empty for a keep-alive
};

// True for exactly six ASCII digits.
bool IsPhoneCode(const std::string& code);

// "host", "host:port" or "[ipv6]:port" as typed by the user. Fills `host` and `port` (the default port when none is
// given). Returns false, changing nothing, for an empty host, a bad port, spaces, a scheme or a path.
bool ParsePhoneAddress(const std::string& text, std::string* host, uint16_t* port);

// The phone's name from a DNS-SD instance name ("Tumon - Pixel 8._tumon-camera._tcp.local"): the part before the
// service type, with DNS escapes ("\032" for a space, "\." for a dot) undone. Empty if it is not a Tumon phone.
std::string PhoneNameFromInstance(const std::string& instance);

// Lower-case hex of a certificate fingerprint, as stored in the settings.
std::string FingerprintHex(const std::vector<uint8_t>& bytes);

// What Tumon sends first. `code` must pass IsPhoneCode.
std::vector<uint8_t> BuildPhoneHello(const std::string& code, uint8_t version = kPhoneVersion);

// The payload of a kPhoneControls packet: a count, then per control its id, minimum, maximum and value. Controls with
// an id this Tumon does not know are left out (a newer phone app); false for a broken list (nothing is changed then).
bool ParsePhoneControls(const std::vector<uint8_t>& payload, std::vector<PhoneControl>* controls);
std::vector<uint8_t> BuildPhoneControls(const std::vector<PhoneControl>& controls);  // for tests and the test phone

// A control change, laptop to phone (version 3): kind 1 (set), the id, the value.
std::vector<uint8_t> BuildPhoneSet(PhoneControlId id, int32_t value);

// The phone's answer to the hello: kPhoneReplySize bytes. False if it is not a Tumon phone.
bool ParsePhoneReply(const uint8_t* data, size_t size, PhoneReply* reply);

// Collects bytes as they arrive and gives whole packets.
class PhonePacketReader {
public:
    // Adds bytes. Returns false once the stream is broken (a packet too large); nothing more is accepted then.
    bool Add(const uint8_t* data, size_t size);
    // Takes the next whole packet, if there is one.
    bool Next(PhonePacket* packet);
    bool Broken() const { return broken_; }

private:
    std::vector<uint8_t> buffer_;
    size_t start_ = 0;
    bool broken_ = false;
};

// Turns the packets into what a decoder needs: parameter sets are kept and put in front of every key frame, and
// nothing is given before the first key frame (it could not be decoded).
class PhoneAccessUnits {
public:
    // Returns true and fills `unit` when the packet gives something to decode.
    bool Take(const PhonePacket& packet, std::vector<uint8_t>* unit);

private:
    std::vector<uint8_t> config_;
    bool started_ = false;
};

// What `adb forward` said (USB, docs/phone-protocol.md): its exit code and everything it printed.
enum class AdbOutcome { Ok, NoPhone, NotAllowed, ManyPhones, Failed };
AdbOutcome ClassifyAdbForward(int exitCode, const std::string& output);

}  // namespace tumon
