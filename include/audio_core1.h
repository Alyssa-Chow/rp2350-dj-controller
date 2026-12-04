#ifndef AUDIO_CORE1_H
#define AUDIO_CORE1_H

#include <stdint.h>

// runs the sd card + wav pwm player on core1 so playback never stalls usb/ui on
// core0. audio plays out AUDIO_PWM_PIN to an external speaker. core0 calls
// audio_core1_start() once, then audio_request_play(track).

void audio_core1_start(void);
void audio_request_play(uint8_t track_index);   // play a track over pwm

#endif /* AUDIO_CORE1_H */
