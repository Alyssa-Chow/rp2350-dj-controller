// neotrellis.h — Adafruit NeoTrellis (seesaw) driver for RP2350 / Pico SDK
// Team 14 "Voltage Drop" — I2C objective
//
// Author: Alyssa (origin/neotrellis-i2c) — tested, working driver.
//
// The NeoTrellis has one chip (Adafruit seesaw, I2C addr 0x2E) that scans the
// 16 pads and drives the 16 NeoPixels. We only ever talk to seesaw over I2C.
//
// Usage:
//   neotrellis_init(i2c1, SDA_PIN, SCL_PIN, INT_PIN);
//   neotrellis_set_pixel(pad, r, g, b);  neotrellis_show();
//   if (neotrellis_pending()) { n = neotrellis_read_events(ev, 8); ... }

#ifndef NEOTRELLIS_H
#define NEOTRELLIS_H

#include <stdbool.h>
#include <stdint.h>
#include "hardware/i2c.h"

#define NEOTRELLIS_ADDR      0x2E   // default, no address jumpers soldered
#define NEOTRELLIS_NUM_PADS  16

typedef struct {
    uint8_t pad;      // 0..15, row-major: 0 = top-left, 15 = bottom-right
    bool    pressed;  // true = press (rising edge), false = release (falling edge)
} neotrellis_event_t;

// sets up I2C + INT pin, resets seesaw, configures NeoPixels and key events. returns false if the board doesn't answer (check wiring / power / address)
bool neotrellis_init(i2c_inst_t *i2c, uint sda_pin, uint scl_pin, uint int_pin);

// 0-255 global scale applied to every set_pixel. Keep this low (~40) on USB
// power: 16 pixels at full white can pull ~1 A
void neotrellis_set_brightness(uint8_t brightness);

// stage a color for one pad (not visible until neotrellis_show())
void neotrellis_set_pixel(uint8_t pad, uint8_t r, uint8_t g, uint8_t b);
void neotrellis_fill(uint8_t r, uint8_t g, uint8_t b);

// push staged colors to seesaw and latch them (SHOW)
bool neotrellis_show(void);

// true when seesaw is holding INT low (shows there are key events to read)
bool neotrellis_pending(void);

// reads up to max events from seesaw's FIFO into out[], returns the count. returns (0 if nothing / error). call when neotrellis_pending() is true
int neotrellis_read_events(neotrellis_event_t *out, int max);

#endif
