#include "ssd1306.hpp"

namespace morseish {
namespace {

constexpr uint8_t kI2cAddrPrimary = 0x3C;
constexpr uint8_t kI2cAddrAlt = 0x3D;

// SSD1306 control bytes.
constexpr uint8_t kCtrlCommand = 0x00;  // Co = 0, D/C# = 0
constexpr uint8_t kCtrlData = 0x40;     // Co = 0, D/C# = 1

// Init sequence for a 64x48 panel with internal charge pump and internal IREF.
constexpr uint8_t kInitSequence[] = {
    0xAE,        // display off
    0xD5, 0x80,  // display clock divide / oscillator frequency
    0xA8, 0x2F,  // multiplex ratio: 48 rows
    0xD3, 0x00,  // display offset 0
    0x40,        // display start line 0
    0x8D, 0x14,  // charge pump on
    0xAD, 0x30,  // internal IREF
    0xA1,        // segment remap (column 127 -> SEG0)
    0xC8,        // COM scan direction remapped
    0xDA, 0x12,  // COM pins: alternative, no left/right remap
    0x81, 0xCF,  // contrast
    0xD9, 0x22,  // pre-charge period
    0xDB, 0x00,  // VCOMH deselect level
    0x20, 0x00,  // memory addressing mode: horizontal
    0xA4,        // resume display from RAM
    0xA6,        // normal (non-inverted) display
    0x2E,        // deactivate scroll
    0xAF,        // display on
};

// Addressing window for the 64x48 glass inside the 128x64 RAM.
constexpr uint8_t kWindowSequence[] = {
    0x21, 0x20, 0x5F,  // column address 32..95
    0x22, 0x00, 0x05,  // page address 0..5
};

constexpr size_t kDataChunk = 32;

}  // namespace

bool Ssd1306::sendCommands(const uint8_t* cmds, size_t n) {
    if (n == 0 || n > 63) return false;
    uint8_t buf[64];
    buf[0] = kCtrlCommand;
    for (size_t i = 0; i < n; ++i) buf[1 + i] = cmds[i];
    return bus_.write(addr_, buf, n + 1);
}

bool Ssd1306::sendData(const uint8_t* data, size_t n) {
    uint8_t buf[1 + kDataChunk];
    buf[0] = kCtrlData;
    while (n > 0) {
        const size_t chunk = n > kDataChunk ? kDataChunk : n;
        for (size_t i = 0; i < chunk; ++i) buf[1 + i] = data[i];
        if (!bus_.write(addr_, buf, chunk + 1)) return false;
        data += chunk;
        n -= chunk;
    }
    return true;
}

bool Ssd1306::begin() {
    ready_ = false;
    const uint8_t candidates[2] = {kI2cAddrPrimary, kI2cAddrAlt};
    for (const uint8_t addr : candidates) {
        addr_ = addr;
        // Probe with display-off first; a missing panel NACKs here.
        const uint8_t probe = 0xAE;
        if (!sendCommands(&probe, 1)) continue;
        if (!sendCommands(kInitSequence, sizeof(kInitSequence))) continue;
        if (!sendCommands(kWindowSequence, sizeof(kWindowSequence))) continue;
        static const uint8_t zeros[Canvas::kBufferSize] = {0};
        if (!sendData(zeros, sizeof(zeros))) continue;
        ready_ = true;
        return true;
    }
    return false;
}

bool Ssd1306::flush(const Canvas& canvas) {
    if (!ready_) return false;
    if (!sendCommands(kWindowSequence, sizeof(kWindowSequence))) return false;
    return sendData(canvas.buffer(), Canvas::kBufferSize);
}

}  // namespace morseish
