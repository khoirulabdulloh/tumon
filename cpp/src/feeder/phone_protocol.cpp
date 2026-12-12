#include "phone_protocol.h"

#include <cstring>

namespace tumon {

namespace {

constexpr char kMagic[8] = {'T', 'U', 'M', 'O', 'N', 'P', 'H', '1'};

uint32_t Read32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3];
}

bool ParsePort(const std::string& text, uint16_t* port) {
    if (text.empty() || text.size() > 5) return false;
    unsigned value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<unsigned>(c - '0');
    }
    if (value == 0 || value > 65535) return false;
    *port = static_cast<uint16_t>(value);
    return true;
}

}  // namespace

bool IsPhoneCode(const std::string& code) {
    if (code.size() != kPhoneCodeLength) return false;
    for (char c : code) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

bool ParsePhoneAddress(const std::string& text, std::string* host, uint16_t* port) {
    if (text.empty() || text.size() > 255) return false;
    for (unsigned char c : text) {
        if (c <= ' ' || c >= 0x7f || c == '/' || c == '@' || c == '?' || c == '#' || c == '\\') return false;
    }
    std::string name;
    uint16_t number = kPhoneDefaultPort;
    if (text[0] == '[') {  // [ipv6] or [ipv6]:port
        const size_t close = text.find(']');
        if (close == std::string::npos || close == 1) return false;
        name = text.substr(1, close - 1);
        const std::string rest = text.substr(close + 1);
        if (!rest.empty() && (rest[0] != ':' || !ParsePort(rest.substr(1), &number))) return false;
        for (char c : name) {
            if (!(c == ':' || c == '.' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
        }
    } else {
        const size_t colon = text.find(':');
        if (colon != std::string::npos) {
            if (text.find(':', colon + 1) != std::string::npos) return false;  // IPv6 needs brackets
            if (!ParsePort(text.substr(colon + 1), &number)) return false;
            name = text.substr(0, colon);
        } else {
            name = text;
        }
        if (name.empty()) return false;
        for (char c : name) {
            if (!(c == '.' || c == '-' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return false;
        }
    }
    *host = name;
    *port = number;
    return true;
}

std::string PhoneNameFromInstance(const std::string& instance) {
    // Case does not matter in DNS names; a final dot may be there or not.
    std::string low = instance;
    for (char& c : low) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    if (!low.empty() && low.back() == '.') low.pop_back();
    const std::string type = std::string(".") + kPhoneServiceType;
    size_t end = std::string::npos;
    for (const std::string& tail : {type + ".local", type}) {
        if (low.size() > tail.size() && low.compare(low.size() - tail.size(), tail.size(), tail) == 0) {
            end = low.size() - tail.size();
            break;
        }
    }
    if (end == std::string::npos) return std::string();
    auto digit = [&](size_t i) { return i < end && instance[i] >= '0' && instance[i] <= '9'; };
    std::string name;
    for (size_t i = 0; i < end; ++i) {
        const char c = instance[i];
        if (c == '\\' && digit(i + 1) && digit(i + 2) && digit(i + 3)) {  // \DDD, a byte in decimal
            const int value = (instance[i + 1] - '0') * 100 + (instance[i + 2] - '0') * 10 + (instance[i + 3] - '0');
            if (value >= 32 && value < 256) name += static_cast<char>(value);
            i += 3;
        } else if (c == '\\' && i + 1 < end) {  // \X, the character itself
            name += instance[++i];
        } else if (static_cast<unsigned char>(c) >= 32) {
            name += c;
        }
    }
    return name;
}

std::string FingerprintHex(const std::vector<uint8_t>& bytes) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (uint8_t b : bytes) {
        out += digits[b >> 4];
        out += digits[b & 15];
    }
    return out;
}

std::vector<uint8_t> BuildPhoneHello(const std::string& code, uint8_t version) {
    std::vector<uint8_t> hello(kPhoneHelloSize, 0);
    memcpy(hello.data(), kMagic, sizeof(kMagic));
    hello[8] = version;
    hello[9] = static_cast<uint8_t>(kPhoneCodeLength);
    for (size_t i = 0; i < kPhoneCodeLength && i < code.size(); ++i) hello[10 + i] = static_cast<uint8_t>(code[i]);
    return hello;
}

namespace {

void Put32(std::vector<uint8_t>* out, int32_t value) {
    const uint32_t v = static_cast<uint32_t>(value);
    for (int shift = 24; shift >= 0; shift -= 8) out->push_back(static_cast<uint8_t>(v >> shift));
}

}  // namespace

bool ParsePhoneControls(const std::vector<uint8_t>& payload, std::vector<PhoneControl>* controls) {
    if (payload.empty()) return false;
    const size_t count = payload[0];
    if (count > kPhoneMaxControls || payload.size() != 1 + count * kPhoneControlEntrySize) return false;
    std::vector<PhoneControl> list;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* p = payload.data() + 1 + i * kPhoneControlEntrySize;
        PhoneControl c;
        const uint8_t id = p[0];
        c.minimum = static_cast<int32_t>(Read32(p + 1));
        c.maximum = static_cast<int32_t>(Read32(p + 5));
        c.value = static_cast<int32_t>(Read32(p + 9));
        if (c.minimum > c.maximum || c.value < c.minimum || c.value > c.maximum) return false;
        if (id < static_cast<uint8_t>(PhoneControlId::Camera) || id > static_cast<uint8_t>(PhoneControlId::WhiteBalance)) continue;
        c.id = static_cast<PhoneControlId>(id);
        bool twice = false;
        for (const PhoneControl& seen : list) twice = twice || seen.id == c.id;
        if (twice) return false;
        list.push_back(c);
    }
    controls->swap(list);
    return true;
}

std::vector<uint8_t> BuildPhoneControls(const std::vector<PhoneControl>& controls) {
    std::vector<uint8_t> out;
    out.push_back(static_cast<uint8_t>(controls.size()));
    for (const PhoneControl& c : controls) {
        out.push_back(static_cast<uint8_t>(c.id));
        Put32(&out, c.minimum);
        Put32(&out, c.maximum);
        Put32(&out, c.value);
    }
    return out;
}

std::vector<uint8_t> BuildPhoneSet(PhoneControlId id, int32_t value) {
    std::vector<uint8_t> out = {1, static_cast<uint8_t>(id)};
    Put32(&out, value);
    return out;
}

bool ParsePhoneReply(const uint8_t* data, size_t size, PhoneReply* reply) {
    if (size < kPhoneReplySize || memcmp(data, kMagic, sizeof(kMagic)) != 0) return false;
    if (data[8] > static_cast<uint8_t>(PhoneReplyStatus::Locked)) return false;
    reply->status = static_cast<PhoneReplyStatus>(data[8]);
    // data[9] is reserved
    reply->width = static_cast<uint16_t>((data[10] << 8) | data[11]);
    reply->height = static_cast<uint16_t>((data[12] << 8) | data[13]);
    return true;
}

bool PhonePacketReader::Add(const uint8_t* data, size_t size) {
    if (broken_) return false;
    if (start_ > 0 && start_ == buffer_.size()) {
        buffer_.clear();
        start_ = 0;
    } else if (start_ > (1u << 20)) {
        buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(start_));
        start_ = 0;
    }
    buffer_.insert(buffer_.end(), data, data + size);
    if (buffer_.size() - start_ >= 4 && Read32(buffer_.data() + start_) > kPhoneMaxPacket) broken_ = true;
    return !broken_;
}

bool PhonePacketReader::Next(PhonePacket* packet) {
    if (broken_) return false;
    const size_t available = buffer_.size() - start_;
    if (available < kPhonePacketHeaderSize) return false;
    const uint8_t* p = buffer_.data() + start_;
    const uint32_t length = Read32(p);
    if (length > kPhoneMaxPacket) {
        broken_ = true;
        return false;
    }
    if (available < kPhonePacketHeaderSize + length) return false;
    packet->flags = p[4];
    uint64_t time = 0;
    for (int i = 0; i < 8; ++i) time = (time << 8) | p[5 + i];
    packet->timestampUs = time;
    packet->payload.assign(p + kPhonePacketHeaderSize, p + kPhonePacketHeaderSize + length);
    start_ += kPhonePacketHeaderSize + length;
    // A new packet header may now be complete: check its size at once.
    if (buffer_.size() - start_ >= 4 && Read32(buffer_.data() + start_) > kPhoneMaxPacket) broken_ = true;
    return true;
}

bool PhoneAccessUnits::Take(const PhonePacket& packet, std::vector<uint8_t>* unit) {
    if (packet.payload.empty()) return false;  // keep-alive
    if (packet.flags & kPhoneControls) return false;  // not a picture
    if (packet.flags & kPhoneConfig) {
        config_ = packet.payload;
        return false;
    }
    const bool key = (packet.flags & kPhoneKeyFrame) != 0;
    if (!key && !started_) return false;
    if (key) {
        if (config_.empty()) return false;  // cannot be decoded without the parameter sets
        started_ = true;
        unit->assign(config_.begin(), config_.end());
        unit->insert(unit->end(), packet.payload.begin(), packet.payload.end());
        return true;
    }
    unit->assign(packet.payload.begin(), packet.payload.end());
    return true;
}

AdbOutcome ClassifyAdbForward(int exitCode, const std::string& output) {
    if (exitCode == 0) return AdbOutcome::Ok;
    std::string lower;
    for (char c : output) lower += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    auto has = [&](const char* text) { return lower.find(text) != std::string::npos; };
    if (has("unauthorized")) return AdbOutcome::NotAllowed;  // the phone has not allowed this computer yet
    if (has("more than one")) return AdbOutcome::ManyPhones;
    if (has("no devices") || has("device offline") || has("not found")) return AdbOutcome::NoPhone;
    return AdbOutcome::Failed;
}

}  // namespace tumon
