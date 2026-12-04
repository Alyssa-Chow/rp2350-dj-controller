#include "wav_player.h"
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/pwm.h"
#include "ff.h"

static uint g_pwm_slice = 0;
static uint g_pwm_chan = 0;
static uint16_t g_pwm_wrap = 255;

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

bool wav_player_init(uint32_t pwm_gpio) {
    gpio_set_function(pwm_gpio, GPIO_FUNC_PWM);

    //NEWAKC
    gpio_set_drive_strength(pwm_gpio, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_slew_rate(pwm_gpio, GPIO_SLEW_RATE_FAST);

    g_pwm_slice = pwm_gpio_to_slice_num(pwm_gpio);
    g_pwm_chan = pwm_gpio_to_channel(pwm_gpio);

    /* Fast PWM carrier (~585 kHz at 150 MHz sysclk with wrap=255) for clean filtering */
    g_pwm_wrap = 255;
    pwm_config cfg = pwm_get_default_config();
    pwm_config_set_clkdiv(&cfg, 1.0f);
    pwm_config_set_wrap(&cfg, g_pwm_wrap);
    pwm_init(g_pwm_slice, &cfg, true);

    //NEWAKC
    pwm_set_clkdiv(g_pwm_slice, 8.0f);

    /* Mid-scale idle level (128/255) */
    pwm_set_chan_level(g_pwm_slice, g_pwm_chan, g_pwm_wrap / 2);
    return true;
}

bool wav_player_parse_header(const char *path, wav_info_t *info) {
    if (!path || !info) {
        return false;
    }
    memset(info, 0, sizeof(*info));

    FIL fil;
    FRESULT fr = f_open(&fil, path, FA_READ);
    if (FR_OK != fr) {
        printf("WAV f_open('%s') failed (%d)\n", path, fr);
        return false;
    }

    uint8_t riff_hdr[12];
    UINT br = 0;
    fr = f_read(&fil, riff_hdr, sizeof(riff_hdr), &br);
    if (fr != FR_OK || br != sizeof(riff_hdr) ||
        memcmp(riff_hdr, "RIFF", 4) != 0 || memcmp(riff_hdr + 8, "WAVE", 4) != 0) {
        printf("Invalid RIFF/WAVE header in '%s'\n", path);
        f_close(&fil);
        return false;
    }

    bool got_fmt = false;
    bool got_data = false;

    while (!got_data) {
        uint8_t chunk_hdr[8];
        fr = f_read(&fil, chunk_hdr, sizeof(chunk_hdr), &br);
        if (fr != FR_OK || br < sizeof(chunk_hdr)) {
            break;
        }
        uint32_t chunk_size = read_u32_le(chunk_hdr + 4);

        if (memcmp(chunk_hdr, "fmt ", 4) == 0 && chunk_size >= 16) {
            uint8_t fmt_buf[16];
            fr = f_read(&fil, fmt_buf, sizeof(fmt_buf), &br);
            if (fr != FR_OK || br != sizeof(fmt_buf)) {
                f_close(&fil);
                return false;
            }
            info->audio_format = read_u16_le(fmt_buf + 0);
            info->num_channels = read_u16_le(fmt_buf + 2);
            info->sample_rate = read_u32_le(fmt_buf + 4);
            info->bits_per_sample = read_u16_le(fmt_buf + 14);
            got_fmt = true;

            uint32_t extra = chunk_size - 16U;
            if (extra > 0) {
                f_lseek(&fil, f_tell(&fil) + extra);
            }
        } else if (memcmp(chunk_hdr, "data", 4) == 0) {
            info->data_offset = (uint32_t)f_tell(&fil);
            info->data_size = chunk_size;
            got_data = true;
        } else {
            f_lseek(&fil, f_tell(&fil) + chunk_size);
        }
    }

    f_close(&fil);

    if (!got_fmt || !got_data) {
        printf("Missing fmt or data chunk in '%s'\n", path);
        return false;
    }
    return true;
}

bool wav_player_play_file(const char *path) {
    wav_info_t info;
    if (!wav_player_parse_header(path, &info)) {
        return false;
    }

    printf("WAV '%s': fmt=%u, ch=%u, rate=%lu Hz, bits=%u, bytes=%lu\n",
           path,
           info.audio_format,
           info.num_channels,
           (unsigned long)info.sample_rate,
           info.bits_per_sample,
           (unsigned long)info.data_size);

    if (info.audio_format != 1 || info.sample_rate == 0 ||
        (info.bits_per_sample != 8 && info.bits_per_sample != 16)) {
        printf("Unsupported WAV format (need 8-bit or 16-bit PCM)\n");
        return false;
    }

    FIL fil;
    FRESULT fr = f_open(&fil, path, FA_READ);
    if (fr != FR_OK) {
        printf("Failed to reopen '%s' (%d)\n", path, fr);
        return false;
    }

    f_lseek(&fil, info.data_offset);

    static uint8_t buf[2048];
    uint32_t remaining = info.data_size;
    uint64_t period_us = 1000000ULL / info.sample_rate;
    uint64_t next_tick = time_us_64();

    while (remaining > 0) {
        UINT to_read = (UINT)((remaining > sizeof(buf)) ? sizeof(buf) : remaining);
        UINT got = 0;
        fr = f_read(&fil, buf, to_read, &got);
        if (fr != FR_OK || got == 0) {
            break;
        }
        remaining -= got;

        size_t idx = 0;
        size_t frame_bytes = (size_t)info.num_channels * (info.bits_per_sample / 8U);
        if (frame_bytes == 0) {
            break;
        }

        while (idx + frame_bytes <= got) {
            uint16_t level = 128;

            if (info.bits_per_sample == 8) {
                /* 8-bit WAV samples are unsigned 0..255 */
                int32_t sum = 0;
                for (uint16_t c = 0; c < info.num_channels; c++) {
                    sum += buf[idx + c];
                }
                level = (uint16_t)(sum / info.num_channels);
            } else {
                /* 16-bit WAV samples are signed little-endian -32768..32767 */
                int32_t sum = 0;
                for (uint16_t c = 0; c < info.num_channels; c++) {
                    size_t off = idx + (size_t)c * 2U;
                    int16_t s = (int16_t)((uint16_t)buf[off] | ((uint16_t)buf[off + 1] << 8));
                    sum += s;
                }
                int32_t avg = sum / (int32_t)info.num_channels;
                level = (uint16_t)(((int32_t)avg + 32768) >> 8); /* Map to 0..255 */
            }

            while (time_us_64() < next_tick) {
                tight_loop_contents();
            }
            pwm_set_chan_level(g_pwm_slice, g_pwm_chan, level);
            next_tick += period_us;
            idx += frame_bytes;
        }
    }

    pwm_set_chan_level(g_pwm_slice, g_pwm_chan, g_pwm_wrap / 2);
    f_close(&fil);
    printf("Finished playing '%s'\n", path);
    return true;
}