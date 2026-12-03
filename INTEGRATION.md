# Voltage Drop — how the firmware fits together

## Audio

Audio plays through the **computer** (Mixxx over USB MIDI). There is no onboard
audio output — no PWM pin, amp, or speaker.

## Two cores

The RP2350 has two cores. We keep the SD work off the USB/UI core:

- **core0** (`main.c`): USB MIDI, NeoTrellis (I2C), pots (ADC), TFT (SPI1) — the
  responsive UI + control surface.
- **core1** (`audio_core1.c`): SD card (SPI0) read for objective 2 — mounts the
  card and, on request from core0, reads + parses a `.wav` header. core0 asks by
  pushing a track number through the inter-core FIFO.

No hardware is shared between cores: SPI0 belongs to core1, everything else to
core0.

## Module graph

```
main.c (core0 loop)
├── midi_usb.c      USB MIDI  (tusb_config.h, usb_descriptors.c)   [objective 1]
├── neotrellis.c    seesaw I2C: keys + NeoPixels                   [objective 3]
├── pots.c          ADC round-robin -> MIDI CC
├── tft.c           ILI9341 over SPI1: mode + pot bars             [objective 4]
├── modes.c         ties pads/pots -> notes/CC, LED colours, TFT
└── audio_core1.c   launches core1 ->
        sd_reader.c (+ wav_player header parse)   SD read          [objective 2]

hw_config.{h,c}     all pins + the no-OS-FatFS callbacks
```

## Control flow (core0 loop)

1. `midi_usb_task()` every pass (services USB).
2. If the NeoTrellis INT pin is low → read key events → `modes_handle_key()` →
   sends notes, updates pad LEDs → `neotrellis_show()`.
3. ~1 kHz: `pots_task()` reads all ADC channels, sends a CC for any that moved.
4. Drain incoming MIDI (hook for Mixxx → LED feedback, not wired yet).
5. ~10 Hz: `modes_update_bars()` redraws changed pot bars on the TFT.

## Mode / pad layout

- Pads 0–13: MIDI notes, note = `36 + mode*16 + pad` (Mixxx sees a unique note
  per mode).
- **Pad 15: cycle mode** (HOTCUE → LOOP → FX → MIXER); recolours LEDs + TFT.
- **Pad 14: read a .wav header from SD** (objective 2 demo; info prints on UART).
- Pots: CC 1..6, same in every mode.

Mixxx mapping: your existing `Voltage-Drop.midi.xml` maps CC1 and note 36; add a
`<control>` per note/CC you want to use.

## Build / flash / test

1. `pio run` (or the PlatformIO build button). All `src/*.c` compile; headers in
   `include/` are on the path.
2. Flash over picoprobe (`pio run -t upload`).
3. Debug console is **UART0** now (picoprobe), not USB — `pio device monitor`.
4. Plug USB into the computer → Mixxx → Preferences → Controllers → "Voltage
   Drop" → Enabled → load the mapping.
5. Press pads (notes), turn pots (CC), press pad 15 (mode changes on TFT + LEDs),
   press pad 14 (SD read; track info prints on the UART console).

## Caveats — read before you build (I could not compile against your toolchain)

- **TinyUSB linkage:** removing `PICO_STDIO_USB` may drop the TinyUSB link. If
  you get `undefined reference to tud_task`, send me the error — the fix is
  framework-specific (see the note in `platformio.ini`).
- **TFT controller:** code assumes **ILI9341**. ST7789/ST7735 need a different
  init + offsets — tell me which panel and I'll swap `tft_init()`.
- **NeoTrellis event size:** `neotrellis_read_events()` reads 1 byte per event
  (standard seesaw). Your course notes mention 4 bytes/event — if presses
  decode wrong, read `count*4` bytes and step by 4 (commented in the file).
- **NeoPixel colour order:** assumed GRB. If red/green look swapped, change the
  order in `neotrellis_set_pixel()`.
- **ADC pins:** set for RP2350B (GPIO40–45). Confirm against the Proton pinout.
