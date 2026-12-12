// Checks for the phone camera wire format (docs/phone-protocol.md).
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/feeder/phone_protocol.h"

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

std::vector<uint8_t> Packet(uint8_t flags, uint64_t time, const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> out;
    const uint32_t n = static_cast<uint32_t>(payload.size());
    out.push_back(static_cast<uint8_t>(n >> 24));
    out.push_back(static_cast<uint8_t>(n >> 16));
    out.push_back(static_cast<uint8_t>(n >> 8));
    out.push_back(static_cast<uint8_t>(n));
    out.push_back(flags);
    for (int i = 7; i >= 0; --i) out.push_back(static_cast<uint8_t>(time >> (i * 8)));
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

}  // namespace

int main() {
    using namespace tumon;

    Check(IsPhoneCode("012345"), "six digits are a code");
    Check(!IsPhoneCode("12345") && !IsPhoneCode("1234567") && !IsPhoneCode("12a456") && !IsPhoneCode(""), "other codes refused");

    std::string host;
    uint16_t port = 0;
    Check(ParsePhoneAddress("192.168.1.20", &host, &port) && host == "192.168.1.20" && port == kPhoneDefaultPort,
          "address without port gets the default port");
    Check(ParsePhoneAddress("pixel.local:5000", &host, &port) && host == "pixel.local" && port == 5000, "name and port");
    Check(ParsePhoneAddress("[fe80::1]:47810", &host, &port) && host == "fe80::1" && port == 47810, "IPv6 in brackets");
    Check(ParsePhoneAddress("[::1]", &host, &port) && host == "::1" && port == kPhoneDefaultPort, "IPv6 without port");
    host = "unchanged";
    Check(!ParsePhoneAddress("", &host, &port), "empty refused");
    Check(!ParsePhoneAddress(":5000", &host, &port), "no host refused");
    Check(!ParsePhoneAddress("phone:0", &host, &port) && !ParsePhoneAddress("phone:65536", &host, &port) &&
              !ParsePhoneAddress("phone:", &host, &port) && !ParsePhoneAddress("phone:12x", &host, &port),
          "bad ports refused");
    Check(!ParsePhoneAddress("rtsp://phone", &host, &port), "scheme refused");
    Check(!ParsePhoneAddress("phone/path", &host, &port), "path refused");
    Check(!ParsePhoneAddress("a b", &host, &port), "space refused");
    Check(!ParsePhoneAddress("fe80::1", &host, &port), "IPv6 without brackets refused");
    Check(!ParsePhoneAddress("[]:5", &host, &port) && !ParsePhoneAddress("[fe80::1", &host, &port), "broken brackets refused");
    Check(host == "unchanged", "a refused address changes nothing");

    Check(PhoneNameFromInstance("Tumon - Pixel 8._tumon-camera._tcp.local") == "Tumon - Pixel 8", "name from instance");
    Check(PhoneNameFromInstance("Tumon\\032-\\032Pixel._TUMON-CAMERA._tcp.local.") == "Tumon - Pixel",
          "DNS escapes and case");
    Check(PhoneNameFromInstance("My\\.Phone._tumon-camera._tcp") == "My.Phone", "escaped dot, no .local");
    Check(PhoneNameFromInstance("Printer._ipp._tcp.local").empty(), "another service is not a phone");
    Check(PhoneNameFromInstance("._tumon-camera._tcp.local").empty(), "no name");
    Check(PhoneNameFromInstance("_tumon-camera._tcp.local").empty(), "the type alone is not a phone");

    const std::vector<uint8_t> hello = BuildPhoneHello("482913");
    Check(hello.size() == kPhoneHelloSize && memcmp(hello.data(), "TUMONPH1", 8) == 0 && hello[8] == 3 && hello[9] == 6 &&
              memcmp(hello.data() + 10, "482913", 6) == 0,
          "hello layout");
    Check(BuildPhoneHello("482913", kPhoneOldVersion)[8] == 2, "hello for an older phone app");

    // Camera controls (version 3).
    {
        const std::vector<PhoneControl> sent = {
            {PhoneControlId::Camera, 0, 1, 1},
            {PhoneControlId::Zoom, 100, 800, 250},
            {PhoneControlId::Exposure, -12, 12, -3},
        };
        const std::vector<uint8_t> payload = BuildPhoneControls(sent);
        Check(payload.size() == 1 + 3 * kPhoneControlEntrySize && payload[0] == 3, "controls layout");
        std::vector<PhoneControl> got;
        Check(ParsePhoneControls(payload, &got) && got == sent, "controls round trip, negative values too");

        std::vector<uint8_t> unknown = payload;
        unknown[1 + 2 * kPhoneControlEntrySize] = 99;  // the third control is one a newer phone app knows
        Check(ParsePhoneControls(unknown, &got) && got.size() == 2, "unknown controls are left out");

        std::vector<PhoneControl> keep = got;
        std::vector<uint8_t> shorter(payload.begin(), payload.end() - 1);
        Check(!ParsePhoneControls(shorter, &got) && got == keep, "a cut list is refused and changes nothing");
        Check(!ParsePhoneControls({}, &got), "an empty payload is refused");
        Check(ParsePhoneControls({0}, &got) && got.empty(), "no controls");
        Check(!ParsePhoneControls(BuildPhoneControls({{PhoneControlId::Zoom, 100, 800, 900}}), &got),
              "a value outside its range is refused");
        Check(!ParsePhoneControls(BuildPhoneControls({{PhoneControlId::Zoom, 800, 100, 100}}), &got),
              "a range upside down is refused");
        Check(!ParsePhoneControls(BuildPhoneControls({{PhoneControlId::Torch, 0, 1, 0}, {PhoneControlId::Torch, 0, 1, 1}}),
                                  &got),
              "the same control twice is refused");
        std::vector<uint8_t> many(1 + 33 * kPhoneControlEntrySize, 0);
        many[0] = 33;
        Check(!ParsePhoneControls(many, &got), "too many controls are refused");

        const std::vector<uint8_t> set = BuildPhoneSet(PhoneControlId::Exposure, -2);
        Check(set.size() == kPhoneSetSize && set[0] == 1 && set[1] == 6 && set[2] == 0xFF && set[5] == 0xFE, "set layout");

        PhonePacket controls;
        controls.flags = kPhoneControls;
        controls.payload = payload;
        PhoneAccessUnits units;
        std::vector<uint8_t> unit;
        Check(!units.Take(controls, &unit), "a controls packet is not given to the decoder");
    }

    const uint8_t okReply[] = {'T', 'U', 'M', 'O', 'N', 'P', 'H', '1', 0, 0, 0x05, 0x00, 0x02, 0xD0};
    PhoneReply reply;
    Check(ParsePhoneReply(okReply, sizeof(okReply), &reply) && reply.status == PhoneReplyStatus::Ok && reply.width == 1280 &&
              reply.height == 720,
          "accepting reply");
    uint8_t wrong[sizeof(okReply)];
    memcpy(wrong, okReply, sizeof(okReply));
    wrong[8] = 1;
    Check(ParsePhoneReply(wrong, sizeof(wrong), &reply) && reply.status == PhoneReplyStatus::WrongCode, "wrong code reply");
    wrong[8] = 9;
    Check(!ParsePhoneReply(wrong, sizeof(wrong), &reply), "unknown status refused");
    wrong[8] = 0;
    wrong[0] = 'X';
    Check(!ParsePhoneReply(wrong, sizeof(wrong), &reply), "not a Tumon phone");
    Check(!ParsePhoneReply(okReply, sizeof(okReply) - 1, &reply), "short reply refused");

    // Packets arriving one byte at a time.
    {
        PhonePacketReader reader;
        std::vector<uint8_t> stream = Packet(kPhoneConfig, 0, {0, 0, 0, 1, 0x67, 0, 0, 0, 1, 0x68});
        const std::vector<uint8_t> key = Packet(kPhoneKeyFrame, 33333, {0, 0, 0, 1, 0x65, 1, 2});
        const std::vector<uint8_t> alive = Packet(0, 40000, {});
        const std::vector<uint8_t> next = Packet(0, 66666, {0, 0, 0, 1, 0x41, 3});
        stream.insert(stream.end(), key.begin(), key.end());
        stream.insert(stream.end(), alive.begin(), alive.end());
        stream.insert(stream.end(), next.begin(), next.end());
        std::vector<PhonePacket> got;
        for (uint8_t byte : stream) {
            Check(reader.Add(&byte, 1), "byte accepted");
            PhonePacket packet;
            while (reader.Next(&packet)) got.push_back(packet);
        }
        Check(got.size() == 4, "four packets");
        if (got.size() == 4) {
            Check(got[0].flags == kPhoneConfig && got[0].payload.size() == 10, "config packet");
            Check(got[1].flags == kPhoneKeyFrame && got[1].timestampUs == 33333 && got[1].payload.size() == 7, "key frame");
            Check(got[2].payload.empty(), "keep-alive");
            Check(got[3].timestampUs == 66666, "time stamp");

            PhoneAccessUnits units;
            std::vector<uint8_t> unit;
            Check(!units.Take(got[3], &unit), "nothing before the first key frame");
            Check(!units.Take(got[0], &unit), "config gives nothing by itself");
            Check(units.Take(got[1], &unit) && unit.size() == 17 && unit[4] == 0x67 && unit[14] == 0x65,
                  "parameter sets in front of the key frame");
            Check(!units.Take(got[2], &unit), "keep-alive gives nothing");
            Check(units.Take(got[3], &unit) && unit.size() == 6 && unit[4] == 0x41, "later pictures as they are");
        }
    }
    {
        PhoneAccessUnits units;
        std::vector<uint8_t> unit;
        PhonePacket key;
        key.flags = kPhoneKeyFrame;
        key.payload = {0, 0, 0, 1, 0x65};
        Check(!units.Take(key, &unit), "a key frame without parameter sets is skipped");
    }
    // Too large a packet breaks the stream, also when it follows a good one in the same read.
    {
        PhonePacketReader reader;
        std::vector<uint8_t> stream = Packet(0, 1, {1, 2, 3});
        const uint8_t huge[] = {0x01, 0x00, 0x00, 0x00};  // 16 MiB
        stream.insert(stream.end(), huge, huge + 4);
        reader.Add(stream.data(), stream.size());
        PhonePacket packet;
        Check(reader.Next(&packet) && packet.payload.size() == 3, "good packet before the broken one");
        Check(!reader.Next(&packet) && reader.Broken(), "too large a packet breaks the stream");
        const uint8_t more = 0;
        Check(!reader.Add(&more, 1), "nothing accepted after that");
    }
    {
        PhonePacketReader reader;
        const uint8_t huge[] = {0xFF, 0xFF, 0xFF, 0xFF, 0};
        Check(!reader.Add(huge, sizeof(huge)) && reader.Broken(), "broken at once when the size arrives");
    }

    Check(FingerprintHex({0x00, 0x0f, 0xa5, 0xff}) == "000fa5ff", "fingerprint in hex");

    Check(ClassifyAdbForward(0, "47810\n") == AdbOutcome::Ok, "adb forward worked");
    Check(ClassifyAdbForward(1, "adb.exe: error: no devices/emulators found\n") == AdbOutcome::NoPhone, "no phone");
    Check(ClassifyAdbForward(1, "error: device offline") == AdbOutcome::NoPhone, "phone offline");
    Check(ClassifyAdbForward(1, "adb.exe: error: device unauthorized.\nThis adb server's $ADB_VENDOR_KEYS is not set") ==
              AdbOutcome::NotAllowed, "phone has not allowed this computer");
    Check(ClassifyAdbForward(1, "adb.exe: error: more than one device/emulator") == AdbOutcome::ManyPhones,
          "several phones");
    Check(ClassifyAdbForward(1, "cannot bind listener: Address already in use") == AdbOutcome::Failed, "other failure");

    if (g_failures == 0) std::printf("All phone protocol checks passed.\n");
    return g_failures == 0 ? 0 : 1;
}
