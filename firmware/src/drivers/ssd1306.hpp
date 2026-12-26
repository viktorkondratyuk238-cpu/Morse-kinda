#pragma once
#include <cstddef>
#include <cstdint>

#include "frontend/canvas.hpp"

namespace morseish {

// Minimal I2C master interface; the target implements it with bit-banged
// GPIO (board wiring swaps SCL/SDA relative to hardware I2C2).
class I2cMaster {
public:
    virtual ~I2cMaster() = default;
    // Writes `len` bytes to the 7-bit address `addr7`.
    // Returns true if the device acknowledged the transfer.
    virtual bool write(uint8_t addr7, const uint8_t* data, size_t len) = 0;
};

// SSD1306 64x48 (0.66" panel, e.g. SSD1306BZ) on a 128x64 display RAM:
// columns 32..95 (0x20..0x5F), pages 0..5, horizontal addressing.
class Ssd1306 {
public:
    explicit Ssd1306(I2cMaster& bus) : bus_(bus) {}

    // Probes 0x3C then 0x3D, sends the 64x48 init sequence and clears RAM.
    bool begin();
    // Sends the whole 64x48 framebuffer (384 bytes) to the panel.
    bool flush(const Canvas& canvas);

    uint8_t address() const { return addr_; }
    bool ready() const { return ready_; }

private:
    bool sendCommands(const uint8_t* cmds, size_t n);
    bool sendData(const uint8_t* data, size_t n);

    I2cMaster& bus_;
    uint8_t addr_ = 0x3C;
    bool ready_ = false;
};

}  // namespace morseish
