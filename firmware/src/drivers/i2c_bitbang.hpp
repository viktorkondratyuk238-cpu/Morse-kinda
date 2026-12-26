#pragma once
#include <cstddef>
#include <cstdint>

#include "ssd1306.hpp"

namespace morseish {

// Software I2C master on two open-drain GPIOs (external 4.7k pull-ups are on
// the board). Used for the OLED on PB15 (SCL) / PA15 (SDA).
class BitBangI2c : public I2cMaster {
public:
    BitBangI2c(uint8_t sclPin, uint8_t sdaPin, uint32_t halfPeriodUs = 2);

    // Configures both lines released (idle high).
    void begin();

    bool write(uint8_t addr7, const uint8_t* data, size_t len) override;

private:
    void delayHalf();
    void sclLow();
    void sclRelease();
    void sdaLow();
    void sdaRelease();
    bool sdaRead();
    void start();
    void stop();
    bool writeByte(uint8_t b);

    uint8_t sclPin_;
    uint8_t sdaPin_;
    uint32_t halfPeriodUs_;
};

}  // namespace morseish
