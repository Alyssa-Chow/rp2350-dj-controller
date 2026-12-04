#include "modes.h"
#include "hw_config.h"
#include "neotrellis.h"
#include "tft.h"
#include "midi_usb.h"
#include "pots.h"
#include "audio_core1.h"
#include <string.h>

// reserved pads (bottom row): play1 | play2 | audio | mode-switch
#define PLAY1_KEY         12      // deck 1 play/pause
#define PLAY2_KEY         13      // deck 2 play/pause
#define AUDIO_KEY         14      // play a wav off the sd card
#define MODE_SWITCH_KEY   15      // cycle hotcue <-> loop
#define NOTE_BASE         36

// cc numbers for the dedicated play/pause pads (pots use cc 1-6)
#define PLAY1_CC          7
#define PLAY2_CC          8

// two modes, both mapped in mixxx (hotcue -> deck 1, loop -> deck 2)
typedef enum { MODE_HOTCUE = 0, MODE_LOOP, MODE_COUNT } mode_t;

static const char *MODE_NAME[MODE_COUNT] = { "HOTCUE", "LOOP" };

// led base colour per mode (driver scales by brightness, so pass full values)
static const uint8_t MODE_RGB[MODE_COUNT][3] = {
    {0,   0,   255},  // hotcue - blue
    {0,   255, 0  },  // loop   - green
};

// tft banner colour per mode
static const uint16_t MODE_TFT[MODE_COUNT] = { TFT_BLUE, TFT_GREEN };

static mode_t g_mode = MODE_HOTCUE;
static bool g_play1 = false;   // deck play state (we track it; green=playing, red=paused)
static bool g_play2 = false;

// scrolling track name (marquee) shown between the banner and the pot bars
static const char *g_now_playing = NULL;
static int g_marquee_off = 0;
#define MQ_X       4
#define MQ_Y       51
#define MQ_SCALE   2
#define MQ_CW      (6 * MQ_SCALE)             // char cell width
#define MQ_VIS     ((TFT_W - MQ_X) / MQ_CW)   // visible chars
#define MQ_PREFIX  "PLAY: "
#define MQ_PLEN    6
#define MQ_GAP     4                          // blank chars before it loops

// play/pause pad colour from its state: green playing, red paused
static void stage_play_led(uint8_t key, bool playing) {
    neotrellis_set_pixel(key, playing ? 0 : 255, playing ? 255 : 0, 0);
}

static void stage_base_leds(void) {
    for (uint8_t k = 0; k < 16; k++) {
        if (k == MODE_SWITCH_KEY)      neotrellis_set_pixel(k, 255, 255, 255); // white
        else if (k == AUDIO_KEY)       neotrellis_set_pixel(k, 0, 255, 255);   // cyan
        else if (k == PLAY1_KEY)       stage_play_led(k, g_play1);
        else if (k == PLAY2_KEY)       stage_play_led(k, g_play2);
        else neotrellis_set_pixel(k, MODE_RGB[g_mode][0], MODE_RGB[g_mode][1], MODE_RGB[g_mode][2]);
    }
}

// logical string = "PLAY: " + name + gap spaces, read with wraparound
static char mq_char(int j, const char *name, int nlen) {
    if (j < MQ_PLEN) return MQ_PREFIX[j];
    j -= MQ_PLEN;
    if (j < nlen) return name[j];
    return ' ';
}

// draw the current VIS-char window (each cell redraws its own bg, no clear needed)
static void marquee_frame(void) {
    if (!g_now_playing) return;
    int nlen = (int)strlen(g_now_playing);
    int total = MQ_PLEN + nlen + MQ_GAP;
    int start = (total > MQ_VIS) ? (g_marquee_off % total) : 0;
    for (int i = 0; i < MQ_VIS; i++) {
        int j = (start + i) % total;
        uint16_t col = (j < MQ_PLEN) ? TFT_CYAN : TFT_WHITE;
        char c = mq_char(j, g_now_playing, nlen);
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');   // font is uppercase only
        tft_draw_char(MQ_X + i * MQ_CW, MQ_Y, c, col, TFT_BLACK, MQ_SCALE);
    }
}

// clear the strip and draw one frame (on track change / full redraw)
static void draw_now_playing(void) {
    tft_fill_rect(0, 48, TFT_W, 20, TFT_BLACK);
    marquee_frame();
}

// advance the scroll one char; call periodically from the main loop
void modes_marquee_tick(void) {
    if (!g_now_playing) return;
    int nlen = (int)strlen(g_now_playing);
    int total = MQ_PLEN + nlen + MQ_GAP;
    if (total <= MQ_VIS) return;          // whole name fits, no scroll
    g_marquee_off = (g_marquee_off + 1) % total;
    marquee_frame();
}

void modes_init(void) {
    g_mode = MODE_HOTCUE;
    g_play1 = false;
    g_play2 = false;
    stage_base_leds();
    neotrellis_show();
    modes_refresh_tft();
}

void modes_handle_key(uint8_t key, bool pressed) {
    if (key == MODE_SWITCH_KEY) {
        if (pressed) {
            g_mode = (mode_t)((g_mode + 1) % MODE_COUNT);
            stage_base_leds();          // recolour pads for new mode
            modes_refresh_tft();
        }
        return;
    }

    // dedicated play/pause pads - toggle the deck, same in every mode
    if (key == PLAY1_KEY) {
        if (pressed) {
            g_play1 = !g_play1;
            midi_send_cc(PLAY1_CC, g_play1 ? 127 : 0);
            stage_play_led(key, g_play1);
        }
        return;
    }
    if (key == PLAY2_KEY) {
        if (pressed) {
            g_play2 = !g_play2;
            midi_send_cc(PLAY2_CC, g_play2 ? 127 : 0);
            stage_play_led(key, g_play2);
        }
        return;
    }

    if (key == AUDIO_KEY) {
        if (pressed) {
            audio_request_play(0);
            g_now_playing = audio_track_name(0);  // show the filename, scrolling
            g_marquee_off = 0;
            draw_now_playing();
            neotrellis_set_pixel(key, 255, 255, 255); // white flash
        } else {
            neotrellis_set_pixel(key, 0, 255, 255);   // back to cyan
        }
        return;
    }

    // normal pad (0-11) -> midi note + led feedback
    uint8_t note = (uint8_t)(NOTE_BASE + g_mode * 16 + key);
    if (pressed) {
        midi_send_note_on(note, 127);
        neotrellis_set_pixel(key, 255, 255, 255);     // bright white while held
    } else {
        midi_send_note_off(note);
        neotrellis_set_pixel(key, MODE_RGB[g_mode][0], MODE_RGB[g_mode][1], MODE_RGB[g_mode][2]);
    }
}

#define BAR_TOP     70
#define BAR_BOTTOM  228
#define BAR_MAXH    (BAR_BOTTOM - BAR_TOP)   // 158 px
#define BAR_W       40

static int prev_fh[NUM_POTS];   // last-drawn fill height, skip redundant redraws

void modes_refresh_tft(void) {
    // banner (changes on mode switch)
    tft_fill_rect(0, 0, TFT_W, 48, MODE_TFT[g_mode]);
    char line[24];
    strcpy(line, "MODE: ");
    strncat(line, MODE_NAME[g_mode], sizeof(line) - strlen(line) - 1);
    tft_draw_string(10, 14, line, TFT_BLACK, MODE_TFT[g_mode], 3);

    // clear below the banner, redraw the track line + all bars
    tft_fill_rect(0, 48, TFT_W, TFT_H - 48, TFT_BLACK);
    marquee_frame();
    for (int i = 0; i < NUM_POTS; i++) prev_fh[i] = -1;
    modes_update_bars();
}

void modes_update_bars(void) {
    for (int i = 0; i < NUM_POTS; i++) {
        int v = pots_last_value((uint8_t)i);          // 0..127
        int fh = v * BAR_MAXH / 127;
        if (fh == prev_fh[i]) continue;               // unchanged
        prev_fh[i] = fh;
        int x = 12 + i * 50;
        tft_fill_rect(x, BAR_TOP, BAR_W, BAR_MAXH, TFT_GREY);      // track
        if (fh > 0) tft_fill_rect(x, BAR_BOTTOM - fh, BAR_W, fh, TFT_GREEN); // level
    }
}
