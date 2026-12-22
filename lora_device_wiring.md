# Compact LoRa device: wiring

**Core parts:** Seeed Wio-E5-LE (SKU 114993120), Winstar WEO004864AWPP3N00000 OLED, 1S LiPo, 868 MHz.

## Power rails

| Name | What it is |
|---|---|
| VBUS | 5 V from USB-C |
| BAT | Battery +, before the switch |
| VSW | Battery +, after the switch |
| 3V3 | Regulator output |
| GND | Common ground for everything |

USB-C → charger → BAT → switch → VSW → regulator → 3V3

Charge with the switch **off**, so the charger can finish properly.

## USB-C socket (charging only)

| USB-C | Connect to |
|---|---|
| VBUS | VBUS |
| CC1 | 5.1 kΩ to GND |
| CC2 | its own 5.1 kΩ to GND |
| GND, shield | GND |
| D+, D- | not connected |

## Charger: MCP73831-2 (4.2 V version, SOT-23-5)

| Pin | Name | Connect to |
|---|---|---|
| 1 | STAT | optional LED cathode; LED anode through 1 kΩ to VBUS |
| 2 | VSS | GND |
| 3 | VBAT | BAT, plus 4.7 µF to GND |
| 4 | VDD | VBUS, plus 4.7 µF to GND |
| 5 | PROG | 47 kΩ to GND (about 21 mA charge) |

## Battery and switch

| From | To |
|---|---|
| Battery + | BAT |
| Battery - | GND |
| Switch, one side | BAT |
| Switch, other side | VSW |
| Optional 100 µF low-ESR | VSW to GND |

## Regulator: AP2112K-3.3 (SOT-23-5)

| Pin | Name | Connect to |
|---|---|---|
| 1 | VIN | VSW, plus 1 µF to GND |
| 2 | GND | GND |
| 3 | EN | VSW |
| 4 | NC | not connected |
| 5 | VOUT | 3V3, plus 1 µF to GND |

## MCU and radio: Wio-E5-LE

| Pin | Name | Connect to |
|---|---|---|
| 1 | VCC | 3V3, plus 100 nF and 10 µF to GND |
| 2, 14, 16, 22 | GND | GND |
| 3 | PA13 / SWDIO | programming pad |
| 4 | PA14 / SWCLK | programming pad |
| 5 | PB15 / SCL | OLED pin 10 |
| 6 | PA15 / SDA | OLED pin 11 |
| 7 | PB4 | OLED pin 9 (reset) |
| 15 | RFIO | U.FL centre pin |
| 17 | RST | programming pad |
| 20 | PB10 | menu button to GND (internal pull-up) |
| 23 | PA0 | Morse key button to GND (internal pull-up) |
| 28 | PB0 | leave floating |
| all others | | not connected |

**RF trace:** keep it short and 50 Ω, over unbroken ground. Add a 0 Ω series resistor with an empty capacitor footprint to GND on each side, in case the antenna needs tuning. Ground the U.FL shell.

## OLED (14-pin tail)

| Pin | Name | Connect to |
|---|---|---|
| 1 | C2N | 1 µF to pin 2 |
| 2 | C2P | 1 µF to pin 1 (same capacitor) |
| 3 | C1P | 1 µF to pin 4 |
| 4 | C1N | 1 µF to pin 3 (same capacitor) |
| 5 | VBAT | VSW, plus 4.7 µF to GND |
| 6 | NC | not connected |
| 7 | VSS | GND |
| 8 | VDD | 3V3, plus 1 µF to GND |
| 9 | RES# | E5 pin 7 |
| 10 | SCL | E5 pin 5, plus 4.7 kΩ to 3V3 |
| 11 | SDA | E5 pin 6, plus 4.7 kΩ to 3V3 |
| 12 | IREF | 390 kΩ to GND (verify) |
| 13 | VCOMH | 4.7 µF, 16 V or higher, to GND |
| 14 | VCC | 4.7 µF, 16 V or higher, to GND |

## Programming pads (ST-Link)

SWDIO, SWCLK, RST, 3V3, GND.

Power the board from its own battery. Use the 3V3 pad only as a voltage reference, and don't connect it to a programmer pin that outputs power.

## Parts list

| Qty | Part |
|---|---|
| 1 | Wio-E5-LE |
| 1 | Winstar WEO004864AWPP3N00000 |
| 1 | Protected 1S LiPo, 40 mAh or more |
| 1 | MCP73831-2 charger |
| 1 | AP2112K-3.3 regulator |
| 1 | USB-C socket |
| 1 | Power switch |
| 2 | Push button (Morse key and menu) |
| 1 | U.FL socket |
| 1 | 868 MHz antenna with U.FL lead |
| 1 | 100 nF capacitor |
| 5 | 1 µF capacitor |
| 5 | 4.7 µF capacitor (16 V or higher) |
| 1 | 10 µF capacitor |
| 1 | 100 µF low-ESR capacitor (optional) |
| 2 | 4.7 kΩ resistor |
| 2 | 5.1 kΩ resistor |
| 1 | 47 kΩ resistor |
| 1 | 390 kΩ resistor |
| 1 | 0 Ω resistor |
| 1 | LED and 1 kΩ resistor (optional) |
| 1 | ST-Link programmer (tool) |

## Firmware notes

- Screen: `U8G2_SSD1306_48X64_WINSTAR_F_SW_I2C u8g2(U8G2_R0, PB15, PA15, PB4);`
- Radio: use RadioLib's STM32WL support. Set the output path and RF switch for the **LE** version.
- First flash: removing readout protection erases the factory AT firmware.
- Low battery: measure 3V3 using the chip's internal reference. When it starts to drop, shut down.
- On 868 MHz, follow the power and airtime limits for your frequency.

## Check before ordering the PCB

1. IREF resistor value against the SSD1306 datasheet.
2. OLED tail footprint, pin 1 and contact side against the Winstar drawing.
3. E5 footprint and RF layout against the Seeed datasheet.
4. Radio switch settings for the LE version in Seeed's documentation.
5. Battery allows at least 21 mA charging and about 80 mA discharge.

**Never transmit without the antenna connected.**
