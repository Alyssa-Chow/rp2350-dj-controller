#include "midi_usb.h"
#include "tusb.h"

#define MIDI_CABLE    0
#define MIDI_CHANNEL  0    /* 0 == MIDI channel 1 */

void midi_usb_init(void) {
    tusb_init();
}

void midi_usb_task(void) {
    tud_task();
}

bool midi_usb_ready(void) {
    return tud_midi_mounted();
}

void midi_send_note_on(uint8_t note, uint8_t velocity) {
    uint8_t msg[3] = { (uint8_t)(0x90 | MIDI_CHANNEL), note, velocity };
    tud_midi_stream_write(MIDI_CABLE, msg, 3);
}

void midi_send_note_off(uint8_t note) {
    uint8_t msg[3] = { (uint8_t)(0x80 | MIDI_CHANNEL), note, 0 };
    tud_midi_stream_write(MIDI_CABLE, msg, 3);
}

void midi_send_cc(uint8_t cc, uint8_t value) {
    uint8_t msg[3] = { (uint8_t)(0xB0 | MIDI_CHANNEL), cc, value };
    tud_midi_stream_write(MIDI_CABLE, msg, 3);
}

bool midi_read(uint8_t *status, uint8_t *data1, uint8_t *data2) {
    if (!tud_midi_available()) {
        return false;
    }
    uint8_t packet[4];
    if (!tud_midi_packet_read(packet)) {
        return false;
    }
    /* packet[0] = cable|CIN; bytes 1..3 are the MIDI message */
    if (status) *status = packet[1];
    if (data1)  *data1  = packet[2];
    if (data2)  *data2  = packet[3];
    return true;
}
