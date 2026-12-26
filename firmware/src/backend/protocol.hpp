#pragma once
#include <cstddef>
#include <cstdint>

namespace morseish {

// Over-the-air frame, 6 bytes:
//   [0] magic (0xA5)
//   [1] version (3 bits) | type (3 bits)
//   [2] msgId  (increments per message, wraps)
//   [3] seq    (increments per frame within a message, wraps)
//   [4] payload ('A'..'Z' for Letter, 0 otherwise)
//   [5] CRC-8 (poly 0x07, init 0x00) over bytes 0..4
constexpr uint8_t kFrameMagic = 0xA5;
constexpr uint8_t kProtocolVersion = 1;
constexpr size_t kFrameSize = 6;

enum class FrameType : uint8_t {
    Letter = 0,
    Space = 1,
    End = 2,
    Ack = 3,
};

struct Frame {
    FrameType type = FrameType::Letter;
    uint8_t msgId = 0;
    uint8_t seq = 0;
    char payload = 0;

    bool operator==(const Frame& o) const {
        return type == o.type && msgId == o.msgId && seq == o.seq && payload == o.payload;
    }
    bool operator!=(const Frame& o) const { return !(*this == o); }
};

// CRC-8/SMBUS: poly 0x07, init 0x00, no reflection, xorout 0x00.
uint8_t crc8(const uint8_t* data, size_t len, uint8_t init = 0);

bool isValidFrame(const Frame& frame);

// Returns false if `frame` is invalid (bad type / payload).
bool encodeFrame(const Frame& frame, uint8_t out[kFrameSize]);

// Returns false on wrong length, magic, version, type, CRC, or payload.
bool decodeFrame(const uint8_t* data, size_t len, Frame& out);

}  // namespace morseish
