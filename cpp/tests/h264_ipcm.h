// A tiny H.264 stream for tests, without an encoder: a 128x64 picture, white left half, black right half, made of
// uncompressed ("I_PCM") macroblocks. The same picture as tools/rtsp_test_server.py.
#pragma once

#include <cstdint>
#include <vector>

namespace tumon_test {

constexpr int kIpcmWidth = 128;
constexpr int kIpcmHeight = 64;

class Bits {
public:
    void Put(uint32_t value, int bits) {
        for (int i = bits - 1; i >= 0; --i) {
            value_ = static_cast<uint8_t>((value_ << 1) | ((value >> i) & 1));
            if (++count_ == 8) {
                out_.push_back(value_);
                value_ = 0;
                count_ = 0;
            }
        }
    }
    void Ue(uint32_t value) {
        const uint32_t code = value + 1;
        int length = 0;
        for (uint32_t c = code; c; c >>= 1) ++length;
        Put(0, length - 1);
        Put(code, length);
    }
    void Align() {
        while (count_) Put(0, 1);
    }
    std::vector<uint8_t> Finish() {
        Put(1, 1);
        Align();
        return out_;
    }

private:
    std::vector<uint8_t> out_;
    uint8_t value_ = 0;
    int count_ = 0;
};

// Start code, NAL header and the payload with emulation prevention bytes.
inline void AppendNal(std::vector<uint8_t>* out, uint8_t header, const std::vector<uint8_t>& rbsp) {
    const uint8_t start[] = {0, 0, 0, 1};
    out->insert(out->end(), start, start + 4);
    out->push_back(header);
    int zeros = 0;
    for (uint8_t byte : rbsp) {
        if (zeros >= 2 && byte <= 3) {
            out->push_back(3);
            zeros = 0;
        }
        out->push_back(byte);
        zeros = byte == 0 ? zeros + 1 : 0;
    }
}

// SPS and PPS, Annex B.
inline std::vector<uint8_t> IpcmConfig() {
    std::vector<uint8_t> out;
    Bits sps;
    sps.Put(66, 8);  // baseline
    sps.Put(0, 8);
    sps.Put(30, 8);  // level 3.0
    sps.Ue(0);
    sps.Ue(0);
    sps.Ue(2);  // picture order count type 2
    sps.Ue(1);
    sps.Put(0, 1);
    sps.Ue(kIpcmWidth / 16 - 1);
    sps.Ue(kIpcmHeight / 16 - 1);
    sps.Put(1, 1);
    sps.Put(1, 1);
    sps.Put(0, 1);
    sps.Put(0, 1);
    AppendNal(&out, 0x67, sps.Finish());
    Bits pps;
    pps.Ue(0);
    pps.Ue(0);
    pps.Put(0, 1);
    pps.Put(0, 1);
    pps.Ue(0);
    pps.Ue(0);
    pps.Ue(0);
    pps.Put(0, 1);
    pps.Put(0, 2);
    pps.Ue(0);
    pps.Ue(0);
    pps.Ue(0);
    pps.Put(1, 1);
    pps.Put(0, 1);
    pps.Put(0, 1);
    AppendNal(&out, 0x68, pps.Finish());
    return out;
}

// One key frame (IDR), Annex B.
inline std::vector<uint8_t> IpcmKeyFrame(int number) {
    Bits b;
    b.Ue(0);
    b.Ue(7);  // I slice
    b.Ue(0);
    b.Put(0, 4);  // frame_num
    b.Ue(static_cast<uint32_t>(number % 2));
    b.Put(0, 1);
    b.Put(0, 1);
    b.Ue(0);
    b.Ue(1);  // no deblocking
    for (int row = 0; row < kIpcmHeight / 16; ++row) {
        for (int column = 0; column < kIpcmWidth / 16; ++column) {
            b.Ue(25);  // I_PCM
            b.Align();
            const uint32_t luma = column < kIpcmWidth / 32 ? 235 : 16;
            for (int i = 0; i < 256; ++i) b.Put(luma, 8);
            for (int i = 0; i < 128; ++i) b.Put(128, 8);
        }
    }
    std::vector<uint8_t> out;
    AppendNal(&out, 0x65, b.Finish());
    return out;
}

}  // namespace tumon_test
