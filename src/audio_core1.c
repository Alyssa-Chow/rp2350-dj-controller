// sd card + wav playback on core1
//
// audio plays out the pwm pin to an external speaker (via an amp). playback is
// a tight blocking loop, so it runs alone on core1 and never stalls usb/ui on
// core0. core0 calls audio_core1_start() once, then audio_request_play(track).
// spi0/sd and the pwm slice belong to core1.

#include "audio_core1.h"
#include "hw_config.h"
#include "sd_reader.h"
#include "wav_player.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include <stdio.h>

// wav files on the sd card root, indexed by the number core0 sends
static const char *TRACKS[] = {
    "audioclubz-audio-club-hyper-techno-2-319836.wav",
    "aapofficial-tidal-wave-2wav-remix-by-aap-ft-leo-valentine-117130.wav",
};
#define NUM_TRACKS (sizeof(TRACKS) / sizeof(TRACKS[0]))

const char *audio_track_name(uint8_t idx) {
    if (idx >= NUM_TRACKS) return NULL;
    return TRACKS[idx];
}

static void core1_entry(void) {
    wav_player_init(AUDIO_PWM_PIN);        // pwm audio out

    sd_reader_t sd = {0};
    bool sd_ok = sd_reader_mount(&sd, "");
    if (!sd_ok) {
        printf("core1: SD mount failed - audio off\n");
    } else {
        sd_reader_list_dir("");
    }

    while (true) {
        uint32_t idx = multicore_fifo_pop_blocking();   // wait for a play request
        if (sd_ok && idx < NUM_TRACKS) {
            wav_player_play_file(TRACKS[idx]);           // play over pwm
        }
    }
}

void audio_core1_start(void) {
    multicore_launch_core1(core1_entry);
}

void audio_request_play(uint8_t track_index) {
    if (multicore_fifo_wready()) {
        multicore_fifo_push_blocking((uint32_t)track_index);
    }
}
