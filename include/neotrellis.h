#ifndef NEOTRELLIS_H
#define NEOTRELLIS_H

#include <stdint.h>
#include <stdbool.h>

/* Minimal Adafruit-seesaw driver for one NeoTrellis 4x4, written from the
 * course's reverse-engineering recipe (not the Adafruit Arduino library).
 *
 * - 16 keys, numbered 0..15 (row-major: 0 = top-left, 15 = bottom-right).
 * - 16 RGB NeoPixels, same numbering.
 *
 * Usage:
 *   neotrellis_init();
 *   ... in the main loop, when INT is low (or just every few ms):
 *   trellis_event_t ev[16];
 *   int n = neotrellis_read_events(ev, 16);
 *   for each ev: ev.key (0..15), ev.pressed (true=press, false=release)
 *   neotrellis_set_pixel(key, r, g, b);  // then:
 *   neotrellis_show();
 */

typedef struct {
    uint8_t key;      /* 0..15 */
    bool    pressed;  /* true = pressed (rising edge), false = released */
} trellis_event_t;

/* Returns true on success. Prints diagnostics over stdio (UART). */
bool neotrellis_init(void);

/* True when the INT pin says at least one key event is waiting. */
bool neotrellis_interrupt_pending(void);

/* Read up to max_events key events. Returns the number read (0..max_events). */
int neotrellis_read_events(trellis_event_t *out, int max_events);

/* Stage a pixel colour (0..255 each). Call neotrellis_show() to display. */
void neotrellis_set_pixel(uint8_t key, uint8_t r, uint8_t g, uint8_t b);

/* Set all 16 pixels to one colour (staged; call show). */
void neotrellis_fill(uint8_t r, uint8_t g, uint8_t b);

/* Push the staged colours to the LEDs. */
void neotrellis_show(void);

#endif /* NEOTRELLIS_H */
