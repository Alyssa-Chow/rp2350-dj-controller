#ifndef WAV_PLAYER_H
#define WAV_PLAYER_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint16_t audio_format;   /* 1 = uncompressed PCM */
    uint16_t num_channels;   /* 1 = mono, 2 = stereo */
    uint32_t sample_rate;    /* e.g. 8000, 16000, 22050, 44100 */
    uint16_t bits_per_sample;/* 8 or 16 */
    uint32_t data_offset;    /* Byte offset where PCM samples begin */
    uint32_t data_size;      /* Byte length of PCM sample data */
} wav_info_t;

bool wav_player_init(uint32_t pwm_gpio);
bool wav_player_parse_header(const char *path, wav_info_t *info);
bool wav_player_play_file(const char *path);

#endif /* WAV_PLAYER_H */