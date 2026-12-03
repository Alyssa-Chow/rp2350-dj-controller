#include "modes.h"
#include "hw_config.h"
#include "neotrellis.h"
#include "tft.h"
#include "midi_usb.h"
#include "pots.h"
#include "audio_core1.h"
#include <string.h>

/* Reserved pads */
#define MODE_SWITCH_KEY   15
#define AUDIO_KEY         14
#define NOTE_BASE         36

typedef enum { MODE_HOTCUE = 0, MODE_LOOP, MODE_FX, MODE_MIXER, MODE_COUNT } mode_t;

static const char *MODE_NAME[MODE_COUNT] = { "HOTCUE", "LOOP", "FX", "MIXER" };

/* Full-range LED base colours per mode. The NeoTrellis driver scales every
 * pixel by its global brightness (set to ~40 in main), so pass full values. */
static const uint8_t MODE_RGB[MODE_COUNT][3] = {
    {0,   0,   255},  /* HOTCUE  - blue    */
    {0,   255, 0  },  /* LOOP    - green   */
    {255, 0,   255},  /* FX      - magenta */
    {255, 160, 0  },  /* MIXER   - amber   */
};

/* TFT banner colour per mode */
static const uint16_t MODE_TFT[MODE_COUNT] = { TFT_BLUE, TFT_GREEN, TFT_MAGENTA, TFT_ORANGE };

static mode_t g_mode = MODE_HOTCUE;

static void stage_base_leds(void) {
    for (uint8_t k = 0; k < 16; k++) {
        if (k == MODE_SWITCH_KEY)      neotrellis_set_pixel(k, 255, 255, 255); /* white */
        else if (k == AUDIO_KEY)       neotrellis_set_pixel(k, 0, 255, 255);   /* cyan  */
        else neotrellis_set_pixel(k, MODE_RGB[g_mode][0], MODE_RGB[g_mode][1], MODE_RGB[g_mode][2]);
    }
}

void modes_init(void) {
    g_mode = MODE_HOTCUE;
    stage_base_leds();
    neotrellis_show();
    modes_refresh_tft();
}

void modes_handle_key(uint8_t key, bool pressed) {
    if (key == MODE_SWITCH_KEY) {
        if (pressed) {
            g_mode = (mode_t)((g_mode + 1) % MODE_COUNT);
            stage_base_leds();          /* re-colour all pads for the new mode */
            modes_refresh_tft();
        }
        return;
    }

    if (key == AUDIO_KEY) {
        if (pressed) {
            audio_request_play(0);
            neotrellis_set_pixel(key, 255, 255, 255); /* white flash */
        } else {
            neotrellis_set_pixel(key, 0, 255, 255);   /* back to cyan base */
        }
        return;
    }

    /* Normal pad -> MIDI note, LED feedback */
    uint8_t note = (uint8_t)(NOTE_BASE + g_mode * 16 + key);
    if (pressed) {
        midi_send_note_on(note, 127);
        neotrellis_set_pixel(key, 255, 255, 255);     /* bright white while held */
    } else {
        midi_send_note_off(note);
        neotrellis_set_pixel(key, MODE_RGB[g_mode][0], MODE_RGB[g_mode][1], MODE_RGB[g_mode][2]);
    }
}

#define BAR_TOP     70
#define BAR_BOTTOM  228
#define BAR_MAXH    (BAR_BOTTOM - BAR_TOP)   /* 158 px */
#define BAR_W       40

static int prev_fh[NUM_POTS];   /* last-drawn fill height, to skip redundant redraws */

void modes_refresh_tft(void) {
    /* Banner (only changes on mode switch, so draw it here) */
    tft_fill_rect(0, 0, TFT_W, 48, MODE_TFT[g_mode]);
    char line[24];
    strcpy(line, "MODE: ");
    strncat(line, MODE_NAME[g_mode], sizeof(line) - strlen(line) - 1);
    tft_draw_string(10, 14, line, TFT_BLACK, MODE_TFT[g_mode], 3);

    /* Clear bar area and force all bars to redraw */
    tft_fill_rect(0, 48, TFT_W, TFT_H - 48, TFT_BLACK);
    for (int i = 0; i < NUM_POTS; i++) prev_fh[i] = -1;
    modes_update_bars();
}

void modes_update_bars(void) {
    for (int i = 0; i < NUM_POTS; i++) {
        int v = pots_last_value((uint8_t)i);          /* 0..127 */
        int fh = v * BAR_MAXH / 127;
        if (fh == prev_fh[i]) continue;               /* unchanged - skip */
        prev_fh[i] = fh;
        int x = 12 + i * 50;
        tft_fill_rect(x, BAR_TOP, BAR_W, BAR_MAXH, TFT_GREY);      /* track */
        if (fh > 0) tft_fill_rect(x, BAR_BOTTOM - fh, BAR_W, fh, TFT_GREEN); /* level */
    }
}
