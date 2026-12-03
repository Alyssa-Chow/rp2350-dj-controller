// Voltage Drop - Team 14 - integrated firmware
//
// core0 (this file): USB MIDI + NeoTrellis (I2C) + pots (ADC) + TFT (SPI1)
// core1 (audio_core1.c): SD card (SPI0) + WAV playback over PWM
//
// Objectives covered:
//   1) USB MIDI   -> midi_usb.c / usb_descriptors.c  (device "Voltage Drop")
//   2) SPI SD     -> sd_reader.c + wav_player.c on core1
//   3) I2C        -> neotrellis.c (seesaw keypad + NeoPixels)
//   4) SPI TFT    -> tft.c  (mode + pot-value display)
//
// Debug printf goes to UART0 (picoprobe), NOT USB, because USB is the MIDI
// device now. Make sure platformio.ini has PICO_STDIO_USB removed.

#include <stdio.h>
#include "pico/stdlib.h"
#include "hw_config.h"
#include "midi_usb.h"
#include "pots.h"
#include "neotrellis.h"
#include "tft.h"
#include "modes.h"
#include "audio_core1.h"

int main(void) {
    stdio_init_all();            /* -> UART0 (GPIO0/1), read via picoprobe */
    sleep_ms(300);
    printf("\n=== Voltage Drop booting ===\n");

    tft_init();
    printf("TFT init done\n");

    pots_init();
    printf("Pots init done (%d channels)\n", NUM_POTS);

    bool trellis_ok = neotrellis_init();
    printf("NeoTrellis init %s\n", trellis_ok ? "OK" : "FAILED");

    midi_usb_init();
    printf("USB MIDI init done - waiting for host\n");

    audio_core1_start();         /* SD + WAV player come up on core1 */

    modes_init();                /* initial LEDs + TFT */

    trellis_event_t ev[16];
    absolute_time_t next_pot = get_absolute_time();
    absolute_time_t next_tft = get_absolute_time();

    while (true) {
        midi_usb_task();         /* tud_task - must run often */

        /* NeoTrellis: read keys when the INT pin fires */
        if (trellis_ok && neotrellis_interrupt_pending()) {
            int n = neotrellis_read_events(ev, 16);
            for (int i = 0; i < n; i++) {
                modes_handle_key(ev[i].key, ev[i].pressed);
            }
            neotrellis_show();   /* push staged LED changes once per batch */
        }

        if (midi_usb_ready()) {
            /* Pots: scan ~1 kHz */
            if (absolute_time_diff_us(get_absolute_time(), next_pot) <= 0) {
                next_pot = make_timeout_time_ms(1);
                pots_task();
            }
            /* Incoming MIDI from Mixxx (LED feedback) - drain for now */
            uint8_t st, d1, d2;
            while (midi_read(&st, &d1, &d2)) {
                /* TODO: light a pad when Mixxx reports a cue/loop set */
                (void)st; (void)d1; (void)d2;
            }
        }

        /* TFT pot bars: refresh ~10 Hz (only changed bars actually redraw) */
        if (absolute_time_diff_us(get_absolute_time(), next_tft) <= 0) {
            next_tft = make_timeout_time_ms(100);
            modes_update_bars();
        }
    }
}
