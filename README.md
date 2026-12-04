# Voltage Drop

A USB-MIDI DJ controller on the RP2350 "Proton" board (ECE 362, Team 14). It
enumerates on a computer as a MIDI device named "Voltage Drop" and drives DJ
software (Mixxx) with a 4x4 RGB pad grid, potentiometers, and a TFT status
screen. It also reads WAV files from an SD card and plays them over its own
speaker.

## Objectives

| # | Objective | Bus | Code |
|---|-----------|-----|------|
| 1 | USB MIDI to a computer | USB (TinyUSB) | `midi_usb.c`, `usb_descriptors.c` |
| 2 | Read a .wav from SD | SPI0 | `sd_reader.c`, `wav_player.c` + `lib/no-OS-FatFS` |
| 3 | 4x4 NeoTrellis RGB pads | I2C0 | `neotrellis.c` |
| 4 | TFT status display | SPI (bit-bang) | `tft.c` |

## How it works

### Two cores
- core0 (`main.c`): USB MIDI, NeoTrellis pads (I2C), pots (ADC), TFT display.
- core1 (`audio_core1.c`): SD card (SPI0) + WAV playback over PWM.

WAV playback is a blocking loop, so it runs on core1 and never stalls the UI on
core0. core0 asks for a track by pushing a number through the inter-core FIFO.

### core0 loop
1. Service USB (`midi_usb_task`).
2. When the NeoTrellis INT pin fires, read key events, send MIDI notes, update pad LEDs.
3. ~1 kHz: read the pots, send a MIDI CC for any that moved.
4. ~10 Hz: redraw changed pot bars on the TFT.

### Pads and modes
- Pads 0-11 send MIDI notes. note = 36 + mode*16 + pad, so each mode sends a different note.
- Pad 15 toggles the mode: HOTCUE (blue) <-> LOOP (green). Both are mapped in Mixxx.
- Pad 14 plays a WAV from the SD card over the speaker, and shows the filename on the TFT.
- Pads 12 and 13 are dedicated play/pause for deck 1 and deck 2 (green = playing, red = paused), the same in every mode.
- Pots send CC 1-6.

The Mixxx mapping (`Voltage-Drop.midi.xml`) wires HOTCUE mode to deck 1, LOOP
mode to deck 2, and the pots to filters, volumes, main gain, and the crossfader.

## Pin map

| Peripheral | Signal | GPIO |
|---|---|---|
| Debug UART | TX / RX | 0 / 1 |
| SD card (SPI0) | SCK / MOSI / MISO / CS | 2 / 3 / 4 / 5 |
| Audio | PWM out | 6 |
| NeoTrellis (I2C0) | SDA / SCL / INT | 28 / 29 / 30 |
| TFT (bit-bang SPI) | SCK / MOSI / CS / DC / RST / BL | 31 / 32 / 33 / 34 / 35 / 36 |
| Pots (ADC) | wipers | 40-45 (ADC0-5) |

Everything runs at 3.3 V. Audio is GPIO6 -> RC low-pass -> amp -> speaker. Each
pot: wiper to its ADC GPIO, outer legs to 3.3 V and GND. All pins live in
`include/hw_config.h`.

## Files

### src/
| File | Role |
|---|---|
| `main.c` | core0 setup + main loop |
| `midi_usb.c` | send/receive MIDI over TinyUSB |
| `usb_descriptors.c` | USB descriptors (device name, one MIDI interface) |
| `modes.c` | pad/mode logic: notes, LED colours, TFT drawing |
| `pots.c` | read the pots, send a CC per pot |
| `neotrellis.c` | NeoTrellis seesaw driver over I2C (pads + NeoPixels) |
| `tft.c` | ILI9341 driver over bit-bang SPI |
| `audio_core1.c` | core1 entry: SD mount + play a track on request |
| `wav_player.c` | parse a WAV header and play it over PWM |
| `sd_reader.c` | FatFs mount / list / read helpers |
| `hw_config.c` | SD card struct + callbacks the SD library needs |
| `fattime_stub.c` | fixed timestamp for FatFs (RP2350 has no RTC) |
| `test_tft.c` | standalone objective-4 test |
| `test_midi.c` | standalone objective-1 test |

### include/
Public headers (one per module), `hw_config.h` (the pin map), and
`tusb_config.h` (TinyUSB settings).

### other
| File | Role |
|---|---|
| `platformio.ini` | build config: platform, framework, build flags |
| `add_tinyusb.py` | build hook that compiles the TinyUSB stack |
| `Voltage-Drop.midi.xml` | Mixxx controller mapping |
| `lib/no-OS-FatFS` | SD / FatFs library (git submodule) |

## Build

PlatformIO with a custom platform (`norandomtechie/platform-raspberrypi`) and the
`picosdk` framework.

```sh
pio run              # build
pio run -t upload    # flash over picoprobe
pio device monitor   # debug console (UART0 over picoprobe)
```

- Debug prints go to UART0, not USB, because USB is the MIDI device.
- The SD library is compiled through `build_src_filter`, not auto-detected.
- `build_dir` points outside the project folder because the project path has a space.

### standalone tests
`test_tft.c` and `test_midi.c` are per-objective tests, excluded from the main
build. To run one, swap it into `build_src_filter` in place of `main.c`.

## Mixxx

Plug the Proton's USB into the computer, copy `Voltage-Drop.midi.xml` into the
Mixxx user mapping folder, then enable "Voltage Drop" under Preferences ->
Controllers and load the mapping.
