# Voltage Drop — hardware wiring (RP2350B "Proton")

Every pin the firmware expects. All of these are in `include/hw_config.h` in one
place — if you move a pin, change it there. No two peripherals share a pin.

## Pin map

| Peripheral | Signal | GPIO | Notes |
| --- | --- | --- | --- |
| Debug UART | TX | 0 | console; read over picoprobe |
| Debug UART | RX | 1 | |
| SD card (SPI0) | SCK | 2 | |
| SD card (SPI0) | MOSI | 3 | |
| SD card (SPI0) | MISO | 4 | |
| SD card (SPI0) | CS | 5 | |
| ~~Audio~~ | — | — | audio plays through the computer (Mixxx); no onboard audio |
| NeoTrellis (I2C0) | SDA | 28 | Alyssa's tested wiring |
| NeoTrellis (I2C0) | SCL | 29 | |
| NeoTrellis (I2C0) | INT | 30 | active-low key interrupt |
| TFT (SPI1) | SCK | 10 | |
| TFT (SPI1) | MOSI | 11 | |
| TFT (SPI1) | MISO | 12 | usually unused |
| TFT (SPI1) | CS | 13 | |
| TFT (SPI1) | DC | 14 | data/command |
| TFT (SPI1) | RST | 15 | |
| TFT (SPI1) | BL | 16 | backlight (or tie to 3.3V) |
| Pots | ADC0–ADC5 | 40–45 | **RP2350B ADC pins are GPIO40–47** |

> If your Proton is actually RP2350**A** (not B), the ADC pins are GPIO26–29.
> Change `ADC_POT_GPIO_BASE` in `hw_config.h` from 40 to 26 (only 4 channels).

## Per-peripheral wiring

**NeoTrellis (I2C):** VIN→3.3V, GND→GND, SDA→GPIO28, SCL→GPIO29, INT→GPIO30.
Use the JST-PH connector for VIN/GND/SDA/SCL; solder one wire to an INT pad for
GPIO7. Board has its own pull-ups. 3.3V is fine (you confirmed the course ran it
at 3.3V); 5V only makes the LEDs brighter.

**SD card breakout (SPI0):** SCK→GPIO2, MOSI(DI)→GPIO3, MISO(DO)→GPIO4,
CS→GPIO5, VCC→3.3V (the Adafruit 254 has a regulator/level shifter), GND→GND.

**TFT (SPI1):** SCK→GPIO10, MOSI(SDI)→GPIO11, (MISO→GPIO12 optional), CS→GPIO13,
DC→GPIO14, RST→GPIO15, LED/BL→GPIO16 (or 3.3V), VCC→3.3V, GND→GND. Firmware
assumes an **ILI9341**; if it's ST7789/ST7735 tell me and I'll swap the init.

**Pots:** each wiper → its ADC GPIO (40–45), outer legs → 3.3V and GND. Rotary
on ADC0–3, slides on ADC4–5. Add more up to ADC7/GPIO47 and bump `NUM_POTS`.

**Audio:** none on the board. Audio plays through the **computer** (Mixxx over
USB MIDI). No PWM pin, RC filter, amp, or speaker to wire. GPIO6 is free.

## Power

- USB-C 5V in; the Proton regulates 3.3V for logic. Everything above runs off
  3.3V (optionally NeoTrellis VIN at 5V for brighter LEDs).
- **NeoPixel current:** 16 LEDs at full white ≈ 1A at 5V, more than a default
  500mA USB port. The firmware keeps LED levels dim (≈40/255) for this reason —
  keep them dim, or budget real 5V current, or you'll brown out.
