#ifndef MODES_H
#define MODES_H

#include <stdint.h>
#include <stdbool.h>

// control-mode state machine. pads 0..13 send notes (note = 36 + mode*16 + pad),
// pad 15 cycles the mode, pad 14 triggers an sd sample. pot ccs (pots.c) are the
// same in every mode.

void modes_init(void);                              // stage leds + draw tft
void modes_handle_key(uint8_t key, bool pressed);   // stage led changes for a key
void modes_refresh_tft(void);                       // redraw banner + bars
void modes_update_bars(void);                       // redraw only changed pot bars

void modes_marquee_tick(void);                      // advance the scrolling track name

#endif /* MODES_H */
