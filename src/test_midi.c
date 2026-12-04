// objective 1 test - usb midi.
// enumerates as "voltage drop" and sends a note on/off plus a ramping cc, so a
// midi monitor or mixxx shows live traffic.
// build_src_filter compiles only this + midi_usb.c + usb_descriptors.c, and
// add_tinyusb.py builds the tinyusb stack.

#include "pico/stdlib.h"
#include "midi_usb.h"
#include <stdio.h>

int main(void) {
    stdio_init_all();            // uart debug
    sleep_ms(300);
    printf("\nObjective 1: USB MIDI test\n");

    midi_usb_init();
    printf("USB MIDI init done - waiting for host\n");

    bool note_on = false;
    uint8_t cc = 0;
    absolute_time_t next = get_absolute_time();

    while (true) {
        midi_usb_task();         // service usb, run often

        if (midi_usb_ready()) {
            if (absolute_time_diff_us(get_absolute_time(), next) <= 0) {
                next = make_timeout_time_ms(500);

                if (!note_on) { midi_send_note_on(36, 127); note_on = true; }
                else          { midi_send_note_off(36);     note_on = false; }

                midi_send_cc(1, cc);
                cc = (uint8_t)((cc + 8) & 0x7F);   // ramp 0..127

                printf("sent note-%s + CC1=%u\n", note_on ? "on" : "off", cc);
            }
        }
    }
}
