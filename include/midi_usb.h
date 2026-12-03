#ifndef MIDI_USB_H
#define MIDI_USB_H

#include <stdint.h>
#include <stdbool.h>

/* Thin wrapper over TinyUSB's MIDI device class. All messages are channel 1
 * (status low nibble 0) on virtual cable 0. */

void midi_usb_init(void);          /* call once, after stdio/clocks are up */
void midi_usb_task(void);          /* call every main-loop pass (runs tud_task) */
bool midi_usb_ready(void);         /* true once the host has mounted us */

void midi_send_note_on(uint8_t note, uint8_t velocity);
void midi_send_note_off(uint8_t note);
void midi_send_cc(uint8_t cc, uint8_t value);

/* Pull one incoming 3-byte message (host -> controller), e.g. LED feedback
 * from Mixxx. Returns true and fills status/data1/data2 if one was waiting. */
bool midi_read(uint8_t *status, uint8_t *data1, uint8_t *data2);

#endif /* MIDI_USB_H */
