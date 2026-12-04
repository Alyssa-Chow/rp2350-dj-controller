// voltage drop - team 14
//
// core0: usb midi + neotrellis (i2c) + pots (adc) + tft
// core1 (audio_core1.c): sd read + wav playback over pwm
//
// objective 1: usb midi     -> midi_usb.c, usb_descriptors.c
// objective 2: sd over spi   -> sd_reader.c, wav_player.c (core1)
// objective 3: i2c pads      -> neotrellis.c
// objective 4: tft over spi  -> tft.c
//
// debug prints go to uart0 via picoprobe (usb is the midi device)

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
    stdio_init_all();            // uart0 debug
    sleep_ms(300);
    printf("\n=== Voltage Drop booting ===\n");

    tft_init();
    printf("TFT init done\n");

    pots_init();
    printf("Pots init done (%d channels)\n", NUM_POTS);

    // neotrellis on i2c0, pins from hw_config.h
    bool trellis_ok = neotrellis_init(TRELLIS_I2C_INST, TRELLIS_SDA_PIN,
                                      TRELLIS_SCL_PIN, TRELLIS_INT_PIN);
    printf("NeoTrellis init %s\n", trellis_ok ? "OK" : "FAILED");
    neotrellis_set_brightness(40);   // dim: 16 pixels full white ~1 a

    midi_usb_init();
    printf("USB MIDI init done - waiting for host\n");

    audio_core1_start();         // sd + wav player on core1

    modes_init();                // initial leds + tft

    neotrellis_event_t ev[8];
    absolute_time_t next_pot = get_absolute_time();
    absolute_time_t next_tft = get_absolute_time();
    absolute_time_t next_mq  = get_absolute_time();

    while (true) {
        midi_usb_task();         // service usb, run often

        // neotrellis: read keys when int fires
        if (trellis_ok && neotrellis_pending()) {
            int n = neotrellis_read_events(ev, 8);
            for (int i = 0; i < n; i++) {
                modes_handle_key(ev[i].pad, ev[i].pressed);
            }
            neotrellis_show();   // push staged led changes
        }

        if (midi_usb_ready()) {
            // pots ~1 khz
            if (absolute_time_diff_us(get_absolute_time(), next_pot) <= 0) {
                next_pot = make_timeout_time_ms(1);
                pots_task();
            }
            // incoming midi from mixxx, drain for now
            uint8_t st, d1, d2;
            while (midi_read(&st, &d1, &d2)) {
                (void)st; (void)d1; (void)d2;
            }
        }

        // tft pot bars ~10 hz (only changed bars redraw)
        if (absolute_time_diff_us(get_absolute_time(), next_tft) <= 0) {
            next_tft = make_timeout_time_ms(100);
            modes_update_bars();
        }

        // scroll the track name ~5 chars/sec
        if (absolute_time_diff_us(get_absolute_time(), next_mq) <= 0) {
            next_mq = make_timeout_time_ms(200);
            modes_marquee_tick();
        }
    }
}
