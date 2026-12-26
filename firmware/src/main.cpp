// Morseish firmware entry point (Seeed LoRa-E5 / STM32WLE5JC).
//
// Wiring: backend (Morse tree, keyer timing, protocol, link, app state machine)
// + frontend (SSD1306 64x48 screen, radio glue, button debounce).
#include <Arduino.h>
#include <stm32wlxx_hal.h>

#include "backend/app.hpp"
#include "backend/link.hpp"
#include "backend/protocol.hpp"
#include "board_pins.hpp"
#include "drivers/i2c_bitbang.hpp"
#include "drivers/radio_radiolib.hpp"
#include "drivers/ssd1306.hpp"
#include "frontend/canvas.hpp"
#include "frontend/ui.hpp"

// Run the MCU from the internal 48 MHz MSI oscillator, without the 32.768 kHz
// LSE crystal. The stock LoRa-E5 mini variant enables LSE and stops in
// Error_Handler() if it does not start within 5 s, which is a known problem on
// some LoRa-E5 batches. Nothing here uses the RTC, so LSE is left off.
extern "C" void SystemClock_Config(void) {
    RCC_OscInitTypeDef osc = {};
    RCC_ClkInitTypeDef clk = {};

    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    osc.OscillatorType = RCC_OSCILLATORTYPE_MSI;
    osc.MSIState = RCC_MSI_ON;
    osc.MSICalibrationValue = RCC_MSICALIBRATION_DEFAULT;
    osc.MSIClockRange = RCC_MSIRANGE_11;  // 48 MHz
    osc.PLL.PLLState = RCC_PLL_NONE;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        while (true) {
        }
    }

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 |
                    RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_HCLK3;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_MSI;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    clk.AHBCLK3Divider = RCC_SYSCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) {
        while (true) {
        }
    }
}

namespace {

using namespace morseish;

constexpr uint32_t kButtonDebounceMs = 20;
constexpr uint32_t kOledRetryMs = 2000;
constexpr uint32_t kRadioRetryMs = 3000;

BitBangI2c i2c(pins::kOledScl, pins::kOledSda);
Ssd1306 oled(i2c);
RadioDriver radio;
App app(Timing{}, kUiLayout);
Link link;
Canvas canvas;

uint32_t g_now = 0;

// Button debounce state.
bool btnRaw = false;
bool btnStable = false;
uint32_t btnChangedAt = 0;

// Display refresh state.
uint32_t lastDrawnHash = 0;
bool displayDirty = true;
uint32_t lastOledTry = 0;

// Radio state.
uint32_t lastRadioTry = 0;
bool msgIdSeeded = false;

void seedMessageIdIfIdle() {
    if (!msgIdSeeded && link.txIdle()) {
        app.seedOutMessageId(radio.randomByte());
        msgIdSeeded = true;
    }
}

void serviceButton(uint32_t now) {
    const bool raw = (digitalRead(pins::kButton) == LOW);
    if (raw != btnRaw) {
        btnRaw = raw;
        btnChangedAt = now;
        return;
    }
    if (btnStable != raw && static_cast<uint32_t>(now - btnChangedAt) >= kButtonDebounceMs) {
        btnStable = raw;
        // Timestamp the physical edge, not the end of the debounce window.
        if (btnStable) {
            app.onButtonDown(btnChangedAt);
        } else {
            app.onButtonUp(btnChangedAt);
        }
    }
}

void serviceRadio(uint32_t now) {
    if (!radio.ready()) {
        if (static_cast<uint32_t>(now - lastRadioTry) >= kRadioRetryMs) {
            lastRadioTry = now;
            if (radio.begin()) seedMessageIdIfIdle();
        }
        return;
    }

    if (radio.irqPending()) {
        if (radio.state() == RadioDriver::State::Transmitting) {
            link.onTxDone(now);
            radio.finishTx();
        } else {
            uint8_t buf[32];
            const int n = radio.readRx(buf, sizeof(buf));
            if (n > 0) link.onRx(buf, static_cast<uint8_t>(n), now);
        }
        radio.startRx();
        return;
    }

    if (radio.state() == RadioDriver::State::Receiving) {
        Frame f;
        if (link.pollTx(f, now)) {
            uint8_t raw[kFrameSize];
            if (encodeFrame(f, raw)) {
                radio.startTx(raw, kFrameSize);
                if (!radio.ready()) lastRadioTry = now;  // startTx failed; re-init later
            }
        }
    }
}

void serviceDisplay(uint32_t now) {
    if (!oled.ready()) {
        if (static_cast<uint32_t>(now - lastOledTry) >= kOledRetryMs) {
            lastOledTry = now;
            if (oled.begin()) displayDirty = true;
        }
        return;
    }

    const ViewState v = app.view();
    const uint32_t hash = viewHash(v);
    if (!displayDirty && hash == lastDrawnHash) return;

    renderUi(canvas, v, kUiLayout);
    if (oled.flush(canvas)) {
        lastDrawnHash = hash;
        displayDirty = false;
    } else if (static_cast<uint32_t>(now - lastOledTry) >= kOledRetryMs) {
        // I2C trouble: re-probe and re-init the panel on a later loop.
        lastOledTry = now;
        oled.begin();
    }
}

}  // namespace

void setup() {
    pinMode(pins::kButton, INPUT_PULLUP);

    // OLED hardware reset pulse on RES# (PB4).
    pinMode(pins::kOledReset, OUTPUT);
    digitalWrite(pins::kOledReset, LOW);
    delay(10);
    digitalWrite(pins::kOledReset, HIGH);
    delay(10);
    i2c.begin();
    oled.begin();

    link.setDeliver([](const Frame& f) { app.onFrame(f, g_now); });
    app.setSender([](const Frame& f) { link.send(f); });

    const uint32_t now = millis();
    lastOledTry = now;
    lastRadioTry = now;
    displayDirty = true;
    if (radio.begin()) seedMessageIdIfIdle();
}

void loop() {
    const uint32_t now = millis();
    g_now = now;

    serviceButton(now);
    app.tick(now);
    link.tick(now);
    serviceRadio(now);
    serviceDisplay(now);
}
