#ifndef MODES_H
#define MODES_H

#include <stdint.h>
#include <stdbool.h>

/* Control-mode state machine. Pads 0..13 send MIDI notes that differ per mode
 * (note = 36 + mode*16 + pad), so Mixxx sees a different note per mode. Pad 15
 * cycles the mode; pad 14 triggers an SD audio sample. Pot CCs (handled in
 * pots.c) are the same in every mode. */

void modes_init(void);                              /* stage LEDs + draw TFT, then show */
void modes_handle_key(uint8_t key, bool pressed);   /* stages LED changes; caller calls show */
void modes_refresh_tft(void);                       /* redraw the whole screen (banner + bars) */
void modes_update_bars(void);                       /* cheap: redraw only pot bars that changed */

#endif /* MODES_H */
