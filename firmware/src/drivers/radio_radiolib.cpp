#include "radio_radiolib.hpp"

#include <RadioLib.h>

namespace morseish {
namespace {

// Seeed LoRa-E5: internal radio, 32 MHz TCXO supplied at 1.7 V.
// EU868 band, 14 dBm, SF9, BW125 kHz, CR 4/7, private sync word.
constexpr uint32_t kFrequency = RADIOLIB_UNIT_MEGA(868);
constexpr uint32_t kBandwidth = RADIOLIB_UNIT_KILO(125);
constexpr uint8_t kSpreadingFactor = 9;
constexpr uint8_t kCodingRate = 7;
constexpr int8_t kPowerDbm = 14;
constexpr uint16_t kPreambleSymbols = 8;

STM32WLx radio = new STM32WLx_Module();
volatile bool s_irq = false;

void onRadioIrq() { s_irq = true; }

// No external RF switch on this board: all pins are RADIOLIB_NC. The table
// entries only tell RadioLib that both the LP and HP power amplifiers exist.
const uint32_t kRfSwitchPins[Module::RFSWITCH_MAX_PINS] = {
    RADIOLIB_NC, RADIOLIB_NC, RADIOLIB_NC, RADIOLIB_NC, RADIOLIB_NC};
const Module::RfSwitchMode_t kRfSwitchTable[] = {
    {STM32WLx::MODE_IDLE, {LOW, LOW, LOW, LOW, LOW}},
    {STM32WLx::MODE_RX, {HIGH, HIGH, LOW, LOW, LOW}},
    {STM32WLx::MODE_TX_LP, {HIGH, HIGH, HIGH, LOW, LOW}},
    {STM32WLx::MODE_TX_HP, {HIGH, LOW, HIGH, LOW, LOW}},
    END_OF_MODE_TABLE,
};

}  // namespace

bool RadioDriver::begin() {
    ready_ = false;
    state_ = State::Idle;

    radio.setRfSwitchTable(kRfSwitchPins, kRfSwitchTable);

    ConfigLoRa_t cfg;
    cfg.frequency = kFrequency;
    cfg.bandwidth = kBandwidth;
    cfg.spreadingFactor = kSpreadingFactor;
    cfg.codingRate = kCodingRate;
    cfg.syncWord = RADIOLIB_LORA_SYNC_WORD_PRIVATE;
    cfg.power = kPowerDbm;
    cfg.preambleLength = kPreambleSymbols;
    radio.tcxoVoltage = RadioLibTCXOVoltage_t::Voltage1V7;

    int16_t st = radio.begin(cfg);
    if (st != RADIOLIB_ERR_NONE) {
        lastError_ = st;
        return false;
    }

    radio.setDio1Action(onRadioIrq);
    s_irq = false;
    st = radio.startReceive();
    if (st != RADIOLIB_ERR_NONE) {
        lastError_ = st;
        return false;
    }
    state_ = State::Receiving;
    ready_ = true;
    return true;
}

bool RadioDriver::startTx(const uint8_t* data, size_t len) {
    if (!ready_ || state_ == State::Transmitting) return false;
    const int16_t st = radio.startTransmit(data, len);
    if (st != RADIOLIB_ERR_NONE) {
        lastError_ = st;
        return false;
    }
    state_ = State::Transmitting;
    return true;
}

bool RadioDriver::startRx() {
    if (!ready_) return false;
    const int16_t st = radio.startReceive();
    if (st != RADIOLIB_ERR_NONE) {
        lastError_ = st;
        return false;
    }
    state_ = State::Receiving;
    return true;
}

bool RadioDriver::irqPending() const { return s_irq; }

void RadioDriver::finishTx() {
    s_irq = false;
    radio.finishTransmit();  // clears IRQ flags, puts the radio in standby
    state_ = State::Idle;
}

int RadioDriver::readRx(uint8_t* buf, size_t maxLen) {
    s_irq = false;
    size_t len = radio.getPacketLength();
    if (len > maxLen) len = maxLen;
    const int16_t st = radio.readData(buf, len);
    if (st != RADIOLIB_ERR_NONE) {
        lastError_ = st;
        // Make sure the radio IRQ is cleared and the NVIC line re-armed even
        // when readData() bailed out before clearing the flags.
        radio.finishReceive();  // standby + clear IRQ (re-arms the radio interrupt)
        return -1;
    }
    return static_cast<int>(len);
}

uint8_t RadioDriver::randomByte() {
    if (!ready_) return 0;
    return radio.randomByte();
}

}  // namespace morseish
