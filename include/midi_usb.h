#ifndef MIDI_USB_H
#define MIDI_USB_H

#include <stdint.h>
#include <stdbool.h>

// midi device over tinyusb. all messages channel 1, cable 0.

void midi_usb_init(void);          // call once after clocks are up
void midi_usb_task(void);          // call every loop pass (runs tud_task)
bool midi_usb_ready(void);         // true once the host has mounted us

void midi_send_note_on(uint8_t note, uint8_t velocity);
void midi_send_note_off(uint8_t note);
void midi_send_cc(uint8_t cc, uint8_t value);

// pull one incoming 3-byte message (host -> device). true if one was waiting.
bool midi_read(uint8_t *status, uint8_t *data1, uint8_t *data2);

#endif /* MIDI_USB_H */
