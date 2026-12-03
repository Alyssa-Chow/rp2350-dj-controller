#ifndef AUDIO_CORE1_H
#define AUDIO_CORE1_H

#include <stdint.h>

/* Runs the SD card + WAV PWM player on core1, so playback (a blocking, timing-
 * sensitive loop) never stalls USB MIDI / the UI on core0. Audio plays out the
 * PWM pin (AUDIO_PWM_PIN) to an external speaker via an amp. core0 calls
 * audio_core1_start() once, then audio_request_play(track) to play a track.
 * SPI0/SD and the PWM slice are owned entirely by core1. */

void audio_core1_start(void);
void audio_request_play(uint8_t track_index);   /* play a track over PWM */

#endif /* AUDIO_CORE1_H */
