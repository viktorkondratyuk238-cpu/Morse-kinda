#pragma once
#include <cstddef>
#include <cstdint>

namespace morseish {

// LoRa radio on the LoRa-E5's internal STM32WL sub-GHz peripheral, driven by
// RadioLib's STM32WLx driver. EU868, 14 dBm, SF9 / BW125.
// The board has no RF switch (RFIO -> R3 0R -> U.FL), so the RF switch table
// only exists to pick the low-power PA in RadioLib.
class RadioDriver {
public:
    enum class State : uint8_t { Idle, Receiving, Transmitting };

    // Initialises the radio and starts continuous receive. Safe to retry.
    bool begin();
    bool ready() const { return ready_; }
    int16_t lastError() const { return lastError_; }
    State state() const { return state_; }

    bool startTx(const uint8_t* data, size_t len);
    bool startRx();

    // True once per radio interrupt (TX done or RX done).
    bool irqPending() const;

    // Call after irqPending() while state() == Transmitting. Leaves the radio
    // in standby (the caller then calls startRx()).
    void finishTx();

    // Call after irqPending() while state() == Receiving. Copies up to
    // maxLen bytes and returns the packet length, or -1 on error / CRC fail.
    int readRx(uint8_t* buf, size_t maxLen);

    uint8_t randomByte();

private:
    bool ready_ = false;
    int16_t lastError_ = 0;
    State state_ = State::Idle;
};

}  // namespace morseish
