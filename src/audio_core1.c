// SD-card read on core1.
//
// Audio now plays through the COMPUTER (Mixxx over USB MIDI) - there is no
// onboard audio output anymore. The PWM player is not used.
//
// This still runs on core1 so the (brief) SD work never hitches core0's USB/UI.
// Its job is objective 2: read a .wav from the SD card over SPI. On a request
// from core0 it opens the file and parses its header, proving the SPI read
// works and giving us the track info (rate/channels/size) to show or log.

#include "audio_core1.h"
#include "hw_config.h"
#include "sd_reader.h"
#include "wav_player.h"      /* only wav_player_parse_header() - no PWM */
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include <stdio.h>

/* WAV files on the SD card root, indexed by the number core0 sends. */
static const char *TRACKS[] = {
    "test.wav",
};
#define NUM_TRACKS (sizeof(TRACKS) / sizeof(TRACKS[0]))

static void core1_entry(void) {
    sd_reader_t sd = {0};
    bool sd_ok = sd_reader_mount(&sd, "");
    if (!sd_ok) {
        printf("core1: SD mount failed (check SPI0 wiring)\n");
    } else {
        sd_reader_list_dir("");
    }

    while (true) {
        uint32_t idx = multicore_fifo_pop_blocking();   /* wait for a read request */
        if (sd_ok && idx < NUM_TRACKS) {
            wav_info_t info;
            if (wav_player_parse_header(TRACKS[idx], &info)) {
                printf("SD read '%s': %lu Hz, %u ch, %u-bit, %lu bytes\n",
                       TRACKS[idx],
                       (unsigned long)info.sample_rate,
                       info.num_channels,
                       info.bits_per_sample,
                       (unsigned long)info.data_size);
            } else {
                printf("SD read '%s' failed\n", TRACKS[idx]);
            }
        }
    }
}

void audio_core1_start(void) {
    multicore_launch_core1(core1_entry);
}

void audio_request_play(uint8_t track_index) {
    /* Misnamed for history: this now requests an SD *read*, not playback. */
    if (multicore_fifo_wready()) {
        multicore_fifo_push_blocking((uint32_t)track_index);
    }
}
