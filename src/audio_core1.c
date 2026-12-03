#include "audio_core1.h"
#include "hw_config.h"
#include "sd_reader.h"
#include "wav_player.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include <stdio.h>

/* WAV files to play, indexed by the number core0 sends. Put these on the SD
 * card root. Add more as you like. */
static const char *TRACKS[] = {
    "test.wav",
};
#define NUM_TRACKS (sizeof(TRACKS) / sizeof(TRACKS[0]))

static void core1_entry(void) {
    wav_player_init(AUDIO_PWM_PIN);

    sd_reader_t sd = {0};
    bool sd_ok = sd_reader_mount(&sd, "");
    if (!sd_ok) {
        printf("core1: SD mount failed - audio disabled (check SPI0 wiring)\n");
    } else {
        sd_reader_list_dir("");
    }

    while (true) {
        uint32_t idx = multicore_fifo_pop_blocking();  /* wait for a play request */
        if (sd_ok && idx < NUM_TRACKS) {
            wav_player_play_file(TRACKS[idx]);          /* blocking - fine on core1 */
        }
    }
}

void audio_core1_start(void) {
    multicore_launch_core1(core1_entry);
}

void audio_request_play(uint8_t track_index) {
    /* Non-blocking-ish: the inter-core FIFO is a few entries deep; if it's full
     * (core1 mid-playback with requests queued) we just drop this one. */
    if (multicore_fifo_wready()) {
        multicore_fifo_push_blocking((uint32_t)track_index);
    }
}
