#include "protocol.hpp"

namespace morseish {

uint8_t crc8(const uint8_t* data, size_t len, uint8_t init) {
    uint8_t crc = init;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            if (crc & 0x80) {
                crc = static_cast<uint8_t>((crc << 1) ^ 0x07);
            } else {
                crc = static_cast<uint8_t>(crc << 1);
            }
        }
    }
    return crc;
}

bool isValidFrame(const Frame& f) {
    switch (f.type) {
        case FrameType::Letter:
            return f.payload >= 'A' && f.payload <= 'Z';
        case FrameType::Space:
        case FrameType::End:
        case FrameType::Ack:
            return f.payload == 0;
    }
    return false;
}

bool encodeFrame(const Frame& f, uint8_t out[kFrameSize]) {
    if (!isValidFrame(f)) return false;
    out[0] = kFrameMagic;
    out[1] = static_cast<uint8_t>((kProtocolVersion << 5) | (static_cast<uint8_t>(f.type) & 0x07u));
    out[2] = f.msgId;
    out[3] = f.seq;
    out[4] = static_cast<uint8_t>(f.payload);
    out[5] = crc8(out, 5);
    return true;
}

bool decodeFrame(const uint8_t* d, size_t len, Frame& out) {
    if (d == nullptr || len != kFrameSize) return false;
    if (d[0] != kFrameMagic) return false;
    const uint8_t version = static_cast<uint8_t>(d[1] >> 5);
    const uint8_t type = static_cast<uint8_t>(d[1] & 0x07u);
    if (version != kProtocolVersion) return false;
    if (type > static_cast<uint8_t>(FrameType::Ack)) return false;
    if (crc8(d, 5) != d[5]) return false;

    Frame f;
    f.type = static_cast<FrameType>(type);
    f.msgId = d[2];
    f.seq = d[3];
    f.payload = static_cast<char>(d[4]);
    if (!isValidFrame(f)) return false;
    out = f;
    return true;
}

}  // namespace morseish
