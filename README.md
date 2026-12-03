# Voltage Drop

USB-MIDI DJ controller firmware for the Purdue **ECE 362** final project (Team 14),
running on the **RP2350B "Proton"** board. The board enumerates as a
class-compliant MIDI device named *Voltage Drop* and acts as a control surface
for DJ software (Mixxx): a 4x4 RGB pad grid, potentiometers, a TFT status
screen, and SD-card `.wav` playback to an external speaker.

---

## Graded objectives

| # | Objective | Bus | Code |
|---|-----------|-----|------|
| 1 | USB MIDI to a computer | USB (TinyUSB device) | `midi_usb.c`, `usb_descriptors.c`, `tusb_config.h` |
| 2 | Read `.wav` from an SD card | SPI0 | `sd_reader.c`, `wav_player.c` + `lib/no-OS-FatFS` |
| 3 | 4x4 NeoTrellis RGB button matrix | I2C0 | `neotrellis.c` (Alyssa's tested driver) |
| 4 | TFT LCD showing mode / parameters | SPI1 | `tft.c`, driven by `modes.c` |

Audio read from the SD card is played out a **PWM pin to an external speaker**
(objective-2 demo and a usable feature). All pins live in one place:
`include/hw_config.h`. Wiring detail is in **HARDWARE.md**; the integration
narrative is in **INTEGRATION.md**; this README is the overview of both plus the
code.

---

## Quick start

```sh
# Build (CLI). If `pio` isn't on PATH, use the full path or the VS Code button.
~/.platformio/penv/bin/pio run

# Flash over the picoprobe debugger
~/.platformio/penv/bin/pio run -t upload

# Debug console is UART0 (via picoprobe), NOT USB — USB is the MIDI device
~/.platformio/penv/bin/pio device monitor
```

Then on the computer: open Mixxx -> Preferences -> Controllers -> **Voltage
Drop** -> Enabled -> load the `Voltage-Drop.midi.xml` mapping. Press pads (notes),
turn pots (CC), press pad 15 (cycle mode), press pad 14 (play a track from SD).

---

## Repository layout

```
platformio.ini        Build config: platform/framework, build_dir, TinyUSB + SD recipe
add_tinyusb.py        Build hook that compiles the TinyUSB stack (see Build notes)
include/              Public headers (one per module) — all on the include path
src/                  Firmware sources
lib/no-OS-FatFS/      SD/FatFs library (git submodule; compiled via build_src_filter)
HARDWARE.md           Full pin map + per-peripheral wiring + power budget
INTEGRATION.md        How the modules fit together (two-core design, control flow)
README.md             This file
```

### `src/` files

| File | Role |
|------|------|
| `main.c` | **core0** entry + main loop. Brings up every peripheral, then services USB MIDI, NeoTrellis keys, pots, and the TFT each pass. |
| `midi_usb.c` | Thin wrapper over TinyUSB's MIDI device class: `note_on/off`, `cc`, and reading incoming messages. |
| `usb_descriptors.c` | USB device/config/string descriptors. Sets the name "Voltage Drop", one MIDI interface. |
| `modes.c` | The control logic: maps pads to MIDI notes per mode, cycles modes, sets pad LED colours, draws the TFT. |
| `pots.c` | Round-robin ADC read of the pots -> one MIDI CC per pot that moves (with a deadband). |
| `neotrellis.c` | Adafruit seesaw (I2C) driver: scans the 16 pads, drives the 16 NeoPixels. Alyssa's tested code. |
| `tft.c` | Minimal ILI9341 SPI driver (fills, rects, 5x7 text). |
| `audio_core1.c` | **core1** entry: mounts the SD card and plays a requested `.wav` over PWM. |
| `wav_player.c` | WAV header parse + PWM playback. |
| `sd_reader.c` | FatFs mount / list / read / stream helpers over the no-OS-FatFS library. |
| `hw_config.c` | Supplies the `spi_t` / `sd_card_t` structs and callbacks the SD library requires. |
| `fattime_stub.c` | `get_fattime()` stub — the RP2350 has no RTC, so FatFs gets a fixed date. |
| `test_tft.c` | Standalone objective-4 test (excluded from the integrated build). |
| `test_midi.c` | Standalone objective-1 test (excluded from the integrated build). |

---

## How it fits together

### Two cores

The RP2350 has two cores; SD/audio is kept off the responsive UI core.

- **core0** (`main.c`): USB MIDI + NeoTrellis (I2C0) + pots (ADC) + TFT (SPI1).
- **core1** (`audio_core1.c`): SD card (SPI0) + WAV PWM playback.

No hardware is shared across cores — SPI0 and the PWM slice belong to core1,
everything else to core0. core0 asks for playback by pushing a track index
through the inter-core FIFO; core1 blocks on that FIFO and plays when asked.

### Module graph

```
main.c (core0 loop)
├── midi_usb.c      USB MIDI       (usb_descriptors.c, tusb_config.h)   [obj 1]
├── neotrellis.c    seesaw I2C: keys + NeoPixels                        [obj 3]
├── pots.c          ADC round-robin -> MIDI CC
├── tft.c           ILI9341 over SPI1                                   [obj 4]
├── modes.c         pads/pots -> notes/CC, LED colours, TFT drawing
└── audio_core1.c   launches core1 ->
        sd_reader.c + wav_player.c   SD read + PWM playback             [obj 2]

hw_config.{h,c}     all pins + the no-OS-FatFS callbacks
```

### core0 main loop (each pass)

1. `midi_usb_task()` — services USB (must run often).
2. If the NeoTrellis INT pin is low: read key events -> `modes_handle_key()` ->
   send notes + stage LED changes -> `neotrellis_show()`.
3. Once the host has mounted us: ~1 kHz `pots_task()` sends a CC for any pot
   that moved; drain any incoming MIDI (hook for Mixxx LED feedback).
4. ~10 Hz `modes_update_bars()` redraws only the TFT pot bars that changed.

### Pad / mode layout

- **Pads 0–13:** MIDI notes. `note = 36 + mode*16 + pad`, so Mixxx sees a unique
  note per mode.
- **Pad 15:** cycle mode — HOTCUE -> LOOP -> FX -> MIXER. Recolours all pads and
  redraws the TFT banner.
- **Pad 14:** play SD track 0 (`test.wav`) over PWM to the speaker.
- **Pots:** CC `1..NUM_POTS`, identical in every mode.

### MIDI details

- Channel 1, virtual cable 0. Note-on velocity 127, note-off velocity 0.
- Pots: 12-bit ADC `>> 5` -> 7-bit CC value, with a 1-count deadband.
- Device: VID `0xCafe`, PID `0x4014`, manufacturer "Team 14", product "Voltage
  Drop", serial "VD-0001" (in `usb_descriptors.c`).

---

## Build system notes

This project uses a **custom PlatformIO setup**, not plain Arduino:

- `platform` = `norandomtechie/platform-raspberrypi` (Proton + picosdk support)
- `framework = picosdk` (maxgerhardt's pico-sdk fork)
- `board = proton`, debug + upload via `picoprobe`

Four things in `platformio.ini` make the integrated build work:

1. **TinyUSB (`extra_scripts = pre:add_tinyusb.py`).** The picosdk framework only
   compiles TinyUSB when stdio is routed to USB, which also pulls in the USB-CDC
   descriptors and clashes with our custom MIDI descriptors. So stdio stays on
   UART and `add_tinyusb.py` compiles just the TinyUSB device stack itself. It
   mirrors the framework's own `build_tinyusb()`. It must be a **`pre:`** script —
   as a `post:` script it fails with *"The main program is already constructed
   and the inline source files are not allowed."*

2. **SD library (`lib_ignore` + `build_src_filter`).** `lib/no-OS-FatFS` declares
   the Arduino framework, so PlatformIO's auto-finder can't build it. We ignore it
   as a library and instead list its specific `.c` files in `build_src_filter`,
   exactly like the `sd-spi` branch.

3. **`fattime_stub.c`.** The RP2350 has no RTC, so the library's `rtc.c` is
   excluded and we provide a fixed `get_fattime()`.

4. **`build_dir = ${sysenv.HOME}/.pio-build-voltagedrop`.** The repo lives under a
   path containing a space (`.../362/362 project/...`). The pico-sdk boot_stage2
   step passes an **unquoted `$BUILD_DIR`**, so a space there breaks the build.
   Relocating the build directory to a space-free, per-user path fixes it and
   stays portable across machines.

**Debug console is UART0 over picoprobe** (`pio device monitor`), because USB is
now the MIDI device — `printf` does not go to USB.

### Per-objective test builds

`test_tft.c` and `test_midi.c` are standalone `main()`s for bringing up one
objective at a time. They're excluded from the integrated build in
`build_src_filter`. To run one alone, flip the filter to exclude `main.c` and
include the test file instead.

---

## Pin map (summary)

Full table and wiring in **HARDWARE.md**. Short version:

| Peripheral | Bus / pins |
|------------|------------|
| Debug UART | UART0 TX=0 RX=1 (read via picoprobe) |
| SD card | SPI0 SCK=2 MOSI=3 MISO=4 CS=5 |
| Audio out | PWM GPIO6 -> RC low-pass -> amp -> speaker |
| NeoTrellis | I2C0 SDA=28 SCL=29 INT=30 |
| TFT | SPI1 SCK=10 MOSI=11 MISO=12 CS=13 DC=14 RST=15 BL=16 |
| Pots | ADC0–5 on GPIO40–45 (RP2350B) |

> If the board is actually RP2350**A**, ADC pins are GPIO26–29 — change
> `ADC_POT_GPIO_BASE` in `hw_config.h` from 40 to 26.

---

## Known caveats / TODO

- **TFT controller:** code assumes **ILI9341**. ST7789/ST7735 need a different
  init sequence and offsets.
- **NeoTrellis event width:** `neotrellis_read_events()` reads 1 byte/event
  (standard seesaw). If presses decode wrong, the course's 4-byte-per-event
  variant is noted in the driver.
- **NeoPixel colour order:** assumed GRB. If red/green look swapped, change the
  order in `neotrellis_set_pixel()`.
- **NeoPixel current:** 16 LEDs at full white ≈ 1 A at 5 V. Brightness is held at
  ~40/255 for this reason — keep it dim or budget real 5 V current.
- **Incoming MIDI -> LED feedback** (e.g. Mixxx reporting a cue/loop) is drained
  but not yet wired to the pads.
- **Mixxx mapping:** `Voltage-Drop.midi.xml` needs a `<control>` entry per
  note/CC you want to use.
- **Audio filter:** GPIO6 is raw PWM and needs the RC low-pass + amp (see
  HARDWARE.md) to sound like audio.
