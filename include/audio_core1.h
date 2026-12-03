#ifndef AUDIO_CORE1_H
#define AUDIO_CORE1_H

#include <stdint.h>

/* SD-card read on core1. Audio plays through the COMPUTER (Mixxx) now - there
 * is no onboard audio output. This exists for objective 2: read a .wav from
 * the SD card over SPI. core0 calls audio_core1_start() once, then
 * audio_request_play(track) to ask core1 to read + parse that track's header.
 * SPI0/SD is owned entirely by core1. */

void audio_core1_start(void);
void audio_request_play(uint8_t track_index);   /* requests an SD read (not playback) */

#endif /* AUDIO_CORE1_H */
