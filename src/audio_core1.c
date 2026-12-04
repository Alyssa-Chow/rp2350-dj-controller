// SD card + WAV playback on core1.
//
// Audio plays out the PWM pin (AUDIO_PWM_PIN) to an external speaker (via an
// amp). Playing a file is a tight, blocking, timing-sensitive loop, so it runs
// alone on core1 and never stalls USB MIDI / the UI on core0. core0 calls
// audio_core1_start() once, then audio_request_play(track) to play a track.
// SPI0/SD and the PWM slice are owned entirely by core1.

#include "audio_core1.h"
#include "hw_config.h"
#include "sd_reader.h"
#include "wav_player.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include <stdio.h>

/* WAV files on the SD card root, indexed by the number core0 sends. */
static const char *TRACKS[] = {
    "audioclubz-audio-club-hyper-techno-2-319836.wav",
    "aapofficial-tidal-wave-2wav-remix-by-aap-ft-leo-valentine-117130.wav",
};
#define NUM_TRACKS (sizeof(TRACKS) / sizeof(TRACKS[0]))

static void core1_entry(void) {
    wav_player_init(AUDIO_PWM_PIN);        /* set up PWM audio out */

    sd_reader_t sd = {0};
    bool sd_ok = sd_reader_mount(&sd, "");
    if (!sd_ok) {
        printf("core1: SD mount failed - audio disabled (check SPI0 wiring)\n");
    } else {
        sd_reader_list_dir("");
    }

    while (true) {
        uint32_t idx = multicore_fifo_pop_blocking();   /* wait for a play request */
        if (sd_ok && idx < NUM_TRACKS) {
            wav_player_play_file(TRACKS[idx]);           /* plays over PWM to the speaker */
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
