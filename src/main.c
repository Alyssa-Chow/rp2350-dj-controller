// Voltage Drop - Team 14 - integrated firmware
//
// core0 (this file): USB MIDI + NeoTrellis (I2C) + pots (ADC) + TFT (SPI1)
// core1 (audio_core1.c): SD card (SPI0) read + WAV playback over PWM to a speaker
//
// Objectives covered:
//   1) USB MIDI   -> midi_usb.c / usb_descriptors.c  (device "Voltage Drop")
//   2) SPI SD     -> sd_reader.c + wav_player.c on core1 (plays .wav over PWM to a speaker)
//   3) I2C        -> neotrellis.c (Alyssa's tested seesaw driver)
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

    /* Alyssa's driver takes the I2C instance + pins. Set these in hw_config.h
       to match how the NeoTrellis is actually wired. */
    bool trellis_ok = neotrellis_init(TRELLIS_I2C_INST, TRELLIS_SDA_PIN,
                                      TRELLIS_SCL_PIN, TRELLIS_INT_PIN);
    printf("NeoTrellis init %s\n", trellis_ok ? "OK" : "FAILED");
    neotrellis_set_brightness(40);   /* dim: 16 pixels full white can pull ~1 A */

    midi_usb_init();
    printf("USB MIDI init done - waiting for host\n");

    audio_core1_start();         /* SD + WAV player come up on core1 */

    modes_init();                /* initial LEDs + TFT */

    neotrellis_event_t ev[8];
    absolute_time_t next_pot = get_absolute_time();
    absolute_time_t next_tft = get_absolute_time();

    while (true) {
        midi_usb_task();         /* tud_task - must run often */

        /* NeoTrellis: read keys when the INT pin fires */
        if (trellis_ok && neotrellis_pending()) {
            int n = neotrellis_read_events(ev, 8);
            for (int i = 0; i < n; i++) {
                modes_handle_key(ev[i].pad, ev[i].pressed);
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
