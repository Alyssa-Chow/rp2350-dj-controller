#include <stdio.h>
#include "pico/stdlib.h"
#include "sd_reader.h"
#include "wav_player.h"
#include "hw_config.h"

int main(void) {
    stdio_init_all();
    sleep_ms(1500);
    printf("Booting Proton RP2350 WAV player...\n");

    wav_player_init(AUDIO_PWM_PIN);

    sd_reader_t sd = {0};
    if (!sd_reader_mount(&sd, "")) {
        printf("SD card mount failed. Check wiring and CS/SPI pins in hw_config.h\n");
        while (true) {
            tight_loop_contents();
        }
    }

    sd_reader_list_dir("");

    /* Replace "test.wav" with a file on your SD card */
    wav_player_play_file("audioclubz-audio-club-hyper-techno-2-319836.wav");

    while (true) {
        tight_loop_contents();
    }
}