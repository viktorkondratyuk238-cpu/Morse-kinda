#pragma once

// Pin map for the Morseish board (Morseish.kicad_sch / Morseish.kicad_pcb).
//
// U3 = Seeed LoRa-E5 (STM32WLE5JC, internal SX126x-class radio, 32 MHz TCXO):
//   PA13  SWDIO        -> J5.3        (SWD header: 1=GND, 2=SWCLK, 3=SWDIO)
//   PA14  SWCLK        -> J5.2
//   PB15  OLED SCL     -> J3.10       (R1 4.7k pull-up to 3V3)
//   PA15  OLED SDA     -> J3.11       (R2 4.7k pull-up to 3V3)
//   PB4   OLED RES#    -> J3.9
//   PA0   button SW2   -> GND         (active low, internal pull-up)
//   RFIO               -> R3 0R -> J4 U.FL antenna
//   RST (pin 17)       unconnected (internal pull-up; SWD reset works)
//
// J3 is a 14-pin 0.7 mm FPC for a 64x48 SSD1306 (SSD1306BZ) panel:
//   charge pump caps on 1-2 and 3-4, VBAT on 5, VSS 7, VDD 8, RES# 9,
//   SCL 10, SDA 11, IREF 12 (R7 DNP -> panel runs on internal IREF),
//   VCOMH 13, VCC 14.
//
// STM32WL hardware I2C2 (AF4) is SCL = PB15, SDA = PA15, which matches the
// OLED wiring, but the display is driven through a small bit-banged I2C
// master so no Wire instance / peripheral setup is needed.
//
// Power: USB-C (J1) -> MCP73831 charger (U1, ~21 mA) -> battery J2 -> slide
// switch SW1 -> VBAT_SW -> AP2112K-3.3 (U2) -> 3V3 rail. SW1 is a hard power
// switch, so there is no firmware entry unless the switch is on.
// No battery-voltage divider and no charger STAT connection exist.

namespace morseish {
namespace pins {

constexpr int kOledScl = PB15;   // J3.10
constexpr int kOledSda = PA15;   // J3.11
constexpr int kOledReset = PB4;  // J3.9
constexpr int kButton = PA0;     // SW2 -> GND, active low

}  // namespace pins
}  // namespace morseish
