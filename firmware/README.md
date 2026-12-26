# Morseish firmware

Firmware for the Morseish board: a Seeed **LoRa-E5** (STM32WLE5JC + internal
SX126x-class radio) with a **64×48 SSD1306** (SSD1306BZ) I²C OLED and a single
push button. Two boards text each other over LoRa (EU868) using Morse code.

```
src/
  backend/      hardware-agnostic logic (host-testable, no Arduino deps)
    morse_tree.*   A–Z Morse binary tree (heap indexed, depth 0..4)
    protocol.*     6-byte LoRa frame codec + CRC-8
    link.*         reliable link: ACK, retry, duplicate suppression
    app.*          button gestures, keyer timing, message state machine
    wrap.*         word wrap for the read view
  frontend/     OLED drawing (framebuffer, fonts, two screens)
    canvas.*       64x48 page-format framebuffer + text/bitmap primitives
    fonts.*        5x7 font (message view) and 3x5 font (full tree)
    ui.*           tree screen + message screen + change hash
  drivers/
    ssd1306.*      SSD1306 64x48 init + flush over I2cMaster
    i2c_bitbang.*  software I2C on PB15 (SCL) / PA15 (SDA)
    radio_radiolib.* RadioLib 8.0.0 STM32WLx wrapper (EU868, SF9, 14 dBm)
  main.cpp      wiring: debounce, timers, radio loop, display refresh
  board_pins.hpp
test/
  test_backend.cpp  host unit tests for the backend (+ two-device simulation)
  test_ui.cpp       host unit tests for canvas, fonts, screens, SSD1306 driver
  preview_ui.cpp    renders every screen to build/preview/*.png
```

## How it behaves

One button (SW2 on PA0, active low), one screen.

**Typing (tree screen).** Press-and-release duration decides the gesture:

| hold time | action while typing | action in read view |
|---|---|---|
| < 300 ms | dot (`.` branch) | scroll message down one line |
| 300 ms – 1.2 s | dash (`-` branch) | exit back to the tree |
| ≥ 1.2 s | open read view | (exit) |

The screen shows the full static A–Z Morse tree (31 nodes, 5 levels deep); the
current position is drawn as an inverted box, and the four letterless depth-4
slots show a 1-px dot. An envelope icon appears bottom-right while a received
message is unread.

After the last symbol, pauses drive the message:

| pause since last release | effect |
|---|---|
| 700 ms | commit current node's letter (if any) and send it |
| 2 s | send a word space (once, if the last thing sent wasn't a space) |
| 10 s | send end-of-message; the next letter starts a new message |

Hold times never time out while the button is still held.

**Reading (message screen, opened by ≥ 1.2 s hold).** Word-wrapped, 10 chars ×
6 rows (5×7 font), with a scrollbar on the right edge when the message is
longer than 6 lines. Only the latest received message is kept; a new message id
from the peer replaces it. A trailing word-gap space is trimmed when
end-of-message arrives. Short press scrolls, longer press exits; opening the
view clears the unread flag and resets the scroll to the top.

## LoRa link

- EU868, 868.0 MHz, BW 125 kHz, SF9, CR 4/7, 14 dBm, preamble 8, private sync
  word `0x12`, LoRa-E5 TCXO at 1.7 V. No RF switch on the board
  (RFIO → R3 0Ω → U.FL).
- Frame (6 bytes): `[0xA5][ver:3|type:3][msgId][seq]['A'..'Z' or 0][CRC-8]`,
  type = Letter / Space / End / Ack. CRC-8 poly 0x07 init 0x00.
- Every data frame is ACKed (duplicates included) and delivered exactly once
  (wrap-aware msgId/seq de-duplication). Un-ACKed frames are retried up to 4
  times, 350 ms apart, then dropped. Outgoing queue holds 16 frames.
- Each letter is sent as soon as it commits, so the peer's message grows live.
- Radio is in continuous RX between transmissions; no deep sleep yet (the
  display also stays on). Battery life is hours-to-days on a small LiPo — add
  display-off / duty-cycled RX later if needed.

## Hardware notes (from the schematic)

- U3 LoRa-E5: PA13/PA14 = SWD (J5: 1 GND, 2 SWCLK, 3 SWDIO). **J5 is SWD, not
  UART** — flash with an ST-Link (pin 2 → SWCLK, pin 3 → SWDIO, pin 1 → GND),
  battery connected and SW1 on. The LoRa-E5 ships with Seeed AT firmware,
  which this overwrites.
- OLED (J3, 14-pin 0.7 mm FPC): SCL = PB15, SDA = PA15 (4.7k pull-ups R1/R2),
  RES# = PB4, IREF resistor R7 is DNP → the init enables the internal IREF
  (`0xAD 0x30`) and internal charge pump (`0x8D 0x14`). STM32WL hardware I2C2
  (AF4) is SCL = PB15 / SDA = PA15, so it does match the wiring; the firmware
  uses bit-banged I2C anyway (I2cMaster interface makes swapping to `Wire`
  trivial).
- Power: USB-C → MCP73831 charger (47k PROG ≈ 21 mA) → J2 battery → SW1 → LDO
  AP2112K-3.3. There is no battery-voltage divider and no charger STAT line to
  the MCU, so battery level / charging state cannot be shown without a board
  change.
- Clock: `main.cpp` overrides the STM32duino `SystemClock_Config` to run from
  MSI 48 MHz **without LSE**. The stock LoRa-E5 variant waits 5 s for the
  32.768 kHz crystal and halts if it fails, which is a known issue on some
  LoRa-E5 batches; this firmware does not use the RTC.

## Browser demo

Open `demo/morseish-demo.html` in any browser — it is self-contained (no server,
no dependencies). It runs a JavaScript port of the backend state machine and
the 64×48 renderer for two simulated devices sharing a LoRa link:

- hold a device's **PRESS & HOLD** button (mouse/touch, or keyboard `A` / `L`)
  to type Morse; the hold meter shows the dot / dash / view thresholds;
- frames fly across the middle "air" column (data chips one way, ACK chips back);
- **▶ Play demo** runs a scripted exchange: A types `SOS`, B reads it, replies
  `OK`, and A reads the reply.

## Build, flash, test

```bash
# Host unit tests (no hardware needed)
./test/run_tests.sh

# Screen previews for inspection -> build/preview/*.png
./test/run_preview.sh

# Build for the board (PlatformIO, STM32duino core + RadioLib 8.0.0)
pio run -e lora_e5
pio run -e lora_e5 -t upload      # needs an ST-Link on J5
```

If `pio` is not on your PATH after `uv tool install platformio`, use
`~/.local/bin/pio`.
