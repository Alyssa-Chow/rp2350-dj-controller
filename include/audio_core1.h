#ifndef AUDIO_CORE1_H
#define AUDIO_CORE1_H

#include <stdint.h>

/* Runs the SD card + WAV player on core1 so that playing a file (which is a
 * blocking, timing-sensitive loop) never stalls USB MIDI / the UI on core0.
 *
 * core0 calls audio_core1_start() once, then audio_request_play(track) to ask
 * core1 to play a track from its table. The SD card and the audio PWM pin are
 * owned entirely by core1 - no other core touches SPI0 or the PWM slice. */

void audio_core1_start(void);
void audio_request_play(uint8_t track_index);

#endif /* AUDIO_CORE1_H */
