#ifndef POTS_H
#define POTS_H

#include <stdint.h>

// reads the wired pots on the adc (round-robin) and sends a midi cc for each one
// that moves. cc = 1 + adc channel. a deadband suppresses jitter.

void pots_init(void);
void pots_task(void);

// last 7-bit value sent for an adc channel (0..7), for the tft bars
uint8_t pots_last_value(uint8_t index);

#endif /* POTS_H */
