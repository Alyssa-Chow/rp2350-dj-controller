#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "ff.h"
#include "hw_config.h"

#define AUDIO_CHUNK_BYTES 1024

typedef struct __attribute__((packed)) {
    char     chunk_id[4];
    uint32_t chunk_size;
    char     format[4];
    char     subchunk1_id[4];
    uint32_t subchunk1_size;
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char     subchunk2_id[4];
    uint32_t subchunk2_size;
} wav_header_t;

static bool parse_wav_header(FIL *fp, wav_header_t *hdr) {
    UINT bytes_read = 0;
    if (f_read(fp, hdr, sizeof(wav_header_t), &bytes_read) != FR_OK ||
        bytes_read != sizeof(wav_header_t)) {
        return false;
    }
    return (strncmp(hdr->chunk_id, "RIFF", 4) == 0 &&
            strncmp(hdr->format, "WAVE", 4) == 0 &&
            strncmp(hdr->subchunk1_id, "fmt ", 4) == 0 &&
            strncmp(hdr->subchunk2_id, "data", 4) == 0 &&
            hdr->audio_format == 1);
}

int main(void) {
    stdio_init_all();
    sleep_ms(1500);

    sd_card_t *pSD = sd_get_by_num(0);
    if (!pSD) {
        printf("SD card 0 not configured\n");
        while (true) { tight_loop_contents(); }
    }

    FRESULT fr = f_mount(&pSD->state.fatfs, "", 1);
    if (fr != FR_OK) {
        printf("SD mount failed: %d\n", fr);
        while (true) { tight_loop_contents(); }
    }

    FIL wav_file;
    fr = f_open(&wav_file, "song.wav", FA_READ);
    if (fr != FR_OK) {
        printf("Failed to open song.wav: %d\n", fr);
        f_unmount("");
        while (true) { tight_loop_contents(); }
    }

    wav_header_t hdr;
    if (!parse_wav_header(&wav_file, &hdr)) {
        printf("Invalid or non-PCM WAV header\n");
        f_close(&wav_file);
        f_unmount("");
        while (true) { tight_loop_contents(); }
    }

    printf("WAV: %lu Hz, %u ch, %u-bit, %lu bytes\n",
           (unsigned long)hdr.sample_rate, hdr.num_channels,
           hdr.bits_per_sample, (unsigned long)hdr.subchunk2_size);

    uint8_t pcm_buf[AUDIO_CHUNK_BYTES];
    uint32_t remaining = hdr.subchunk2_size;

    while (remaining > 0) {
        UINT to_read = (remaining < sizeof(pcm_buf)) ? (UINT)remaining : sizeof(pcm_buf);
        UINT bytes_read = 0;
        fr = f_read(&wav_file, pcm_buf, to_read, &bytes_read);
        if (fr != FR_OK || bytes_read == 0) {
            printf("Read error: %d\n", fr);
            break;
        }
        remaining -= bytes_read;
    }

    f_close(&wav_file);
    f_unmount("");
    printf("Finished song.wav\n");

    while (true) {
        tight_loop_contents();
    }
}