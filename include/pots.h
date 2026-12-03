#ifndef POTS_H
#define POTS_H

#include <stdint.h>

/* Reads NUM_POTS potentiometers on the ADC (round-robin, one SAR behind a
 * mux) and sends a MIDI CC for each one that moves. CC numbers are 1..NUM_POTS.
 *
 * Call pots_init() once, then pots_task() in the main loop. A small deadband
 * suppresses ADC jitter so we don't flood the bus with near-duplicate CCs. */

void pots_init(void);
void pots_task(void);

/* Last 7-bit value sent for a pot (0..NUM_POTS-1); handy for the TFT. */
uint8_t pots_last_value(uint8_t index);

#endif /* POTS_H */
