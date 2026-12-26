#include "i2c_bitbang.hpp"

#include <Arduino.h>

namespace morseish {

BitBangI2c::BitBangI2c(uint8_t sclPin, uint8_t sdaPin, uint32_t halfPeriodUs)
    : sclPin_(sclPin), sdaPin_(sdaPin), halfPeriodUs_(halfPeriodUs) {}

void BitBangI2c::delayHalf() { delayMicroseconds(halfPeriodUs_); }

void BitBangI2c::begin() {
    pinMode(sclPin_, OUTPUT_OPEN_DRAIN);
    pinMode(sdaPin_, OUTPUT_OPEN_DRAIN);
    digitalWrite(sclPin_, HIGH);
    digitalWrite(sdaPin_, HIGH);
    delay(1);
}

void BitBangI2c::sclLow() { digitalWrite(sclPin_, LOW); }
void BitBangI2c::sclRelease() { digitalWrite(sclPin_, HIGH); }
void BitBangI2c::sdaLow() { digitalWrite(sdaPin_, LOW); }
void BitBangI2c::sdaRelease() { digitalWrite(sdaPin_, HIGH); }

bool BitBangI2c::sdaRead() {
    // Switch to input to sample the line (ACK), then back to open-drain.
    pinMode(sdaPin_, INPUT_PULLUP);
    const bool high = (digitalRead(sdaPin_) == HIGH);
    pinMode(sdaPin_, OUTPUT_OPEN_DRAIN);
    return high;
}

void BitBangI2c::start() {
    sdaRelease();
    delayHalf();
    sclRelease();
    delayHalf();
    sdaLow();  // SDA falls while SCL is high: START
    delayHalf();
    sclLow();
    delayHalf();
}

void BitBangI2c::stop() {
    sdaLow();
    delayHalf();
    sclRelease();
    delayHalf();
    sdaRelease();  // SDA rises while SCL is high: STOP
    delayHalf();
}

bool BitBangI2c::writeByte(uint8_t b) {
    for (int bit = 7; bit >= 0; --bit) {
        sclLow();
        if ((b >> bit) & 1u) {
            sdaRelease();
        } else {
            sdaLow();
        }
        delayHalf();
        sclRelease();
        delayHalf();
    }
    // ACK slot: release SDA and clock it once, then sample.
    sclLow();
    sdaRelease();
    delayHalf();
    sclRelease();
    delayHalf();
    const bool ack = !sdaRead();
    sclLow();
    return ack;
}

bool BitBangI2c::write(uint8_t addr7, const uint8_t* data, size_t len) {
    start();
    bool ack = writeByte(static_cast<uint8_t>(addr7 << 1));
    for (size_t i = 0; ack && i < len; ++i) {
        ack = writeByte(data[i]);
    }
    stop();
    return ack;
}

}  // namespace morseish
