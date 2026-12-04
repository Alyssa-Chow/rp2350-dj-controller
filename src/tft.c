#include "tft.h"
#include "hw_config.h"
#include "pico/stdlib.h"
#include <string.h>

/* ---------------- low-level: SOFTWARE (bit-bang) SPI ----------------
 * The TFT is driven by bit-banging, so its pins can be any GPIOs (they do not
 * have to be hardware-SPI pins, and they don't collide with the SD card's
 * SPI0). Mode 0, MSB first: data is set while SCK is low, latched on the
 * rising edge. gpio_put is used (not raw SIO regs) so it works for GPIO > 31. */
static inline void cs_sel(bool on)  { gpio_put(TFT_CS_PIN, on ? 0 : 1); } /* active low */
static inline void dc_set(bool data){ gpio_put(TFT_DC_PIN, data ? 1 : 0); }

static void spi_write_sw(const uint8_t *data, size_t n) {
    for (size_t i = 0; i < n; i++) {
        uint8_t b = data[i];
        for (int bit = 7; bit >= 0; bit--) {
            gpio_put(TFT_MOSI_PIN, (b >> bit) & 1);
            gpio_put(TFT_SCK_PIN, 1);   /* rising edge: display samples MOSI */
            gpio_put(TFT_SCK_PIN, 0);
        }
    }
}

static void tft_cmd(uint8_t c, const uint8_t *args, size_t nargs) {
    cs_sel(true);
    dc_set(false);
    spi_write_sw(&c, 1);
    if (args && nargs) {
        dc_set(true);
        spi_write_sw(args, nargs);
    }
    cs_sel(false);
}

static void set_window(int x, int y, int w, int h) {
    int x1 = x + w - 1, y1 = y + h - 1;
    uint8_t ca[4] = { (uint8_t)(x >> 8), (uint8_t)x, (uint8_t)(x1 >> 8), (uint8_t)x1 };
    uint8_t ra[4] = { (uint8_t)(y >> 8), (uint8_t)y, (uint8_t)(y1 >> 8), (uint8_t)y1 };
    tft_cmd(0x2A, ca, 4);   /* CASET */
    tft_cmd(0x2B, ra, 4);   /* RASET */
    tft_cmd(0x2C, NULL, 0); /* RAMWR - pixel data follows */
}

/* ---------------- init ---------------- */
void tft_init(void) {
    /* SCK + MOSI as plain GPIO outputs (bit-banged), SCK idles low */
    gpio_init(TFT_SCK_PIN);  gpio_set_dir(TFT_SCK_PIN, GPIO_OUT);  gpio_put(TFT_SCK_PIN, 0);
    gpio_init(TFT_MOSI_PIN); gpio_set_dir(TFT_MOSI_PIN, GPIO_OUT); gpio_put(TFT_MOSI_PIN, 0);

    gpio_init(TFT_CS_PIN);  gpio_set_dir(TFT_CS_PIN, GPIO_OUT);  gpio_put(TFT_CS_PIN, 1);
    gpio_init(TFT_DC_PIN);  gpio_set_dir(TFT_DC_PIN, GPIO_OUT);
    gpio_init(TFT_RST_PIN); gpio_set_dir(TFT_RST_PIN, GPIO_OUT);
    gpio_init(TFT_BL_PIN);  gpio_set_dir(TFT_BL_PIN, GPIO_OUT);  gpio_put(TFT_BL_PIN, 1); /* backlight on */

    /* hardware reset */
    gpio_put(TFT_RST_PIN, 1); sleep_ms(5);
    gpio_put(TFT_RST_PIN, 0); sleep_ms(20);
    gpio_put(TFT_RST_PIN, 1); sleep_ms(150);

    /* ILI9341 init (condensed Adafruit sequence) */
    tft_cmd(0x01, NULL, 0); sleep_ms(150);              /* SWRESET */
    tft_cmd(0xCF, (const uint8_t[]){0x00,0xC1,0x30}, 3);
    tft_cmd(0xED, (const uint8_t[]){0x64,0x03,0x12,0x81}, 4);
    tft_cmd(0xE8, (const uint8_t[]){0x85,0x00,0x78}, 3);
    tft_cmd(0xCB, (const uint8_t[]){0x39,0x2C,0x00,0x34,0x02}, 5);
    tft_cmd(0xF7, (const uint8_t[]){0x20}, 1);
    tft_cmd(0xEA, (const uint8_t[]){0x00,0x00}, 2);
    tft_cmd(0xC0, (const uint8_t[]){0x23}, 1);          /* power control 1 */
    tft_cmd(0xC1, (const uint8_t[]){0x10}, 1);          /* power control 2 */
    tft_cmd(0xC5, (const uint8_t[]){0x3E,0x28}, 2);     /* VCOM 1 */
    tft_cmd(0xC7, (const uint8_t[]){0x86}, 1);          /* VCOM 2 */
    tft_cmd(0x36, (const uint8_t[]){0x28}, 1);          /* MADCTL: landscape 320x240, BGR */
    tft_cmd(0x3A, (const uint8_t[]){0x55}, 1);          /* 16-bit colour */
    tft_cmd(0xB1, (const uint8_t[]){0x00,0x18}, 2);     /* frame rate */
    tft_cmd(0xB6, (const uint8_t[]){0x08,0x82,0x27}, 3);/* display function */
    tft_cmd(0x11, NULL, 0); sleep_ms(120);             /* sleep out */
    tft_cmd(0x29, NULL, 0); sleep_ms(20);              /* display on */

    tft_fill_screen(TFT_BLACK);
}

/* ---------------- drawing ---------------- */
void tft_fill_rect(int x, int y, int w, int h, uint16_t color) {
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > TFT_W || y + h > TFT_H) {
        /* clip trivially: skip out-of-range to stay safe */
        if (x >= TFT_W || y >= TFT_H) return;
        if (x < 0) { w += x; x = 0; }
        if (y < 0) { h += y; y = 0; }
        if (x + w > TFT_W) w = TFT_W - x;
        if (y + h > TFT_H) h = TFT_H - y;
        if (w <= 0 || h <= 0) return;
    }
    set_window(x, y, w, h);
    uint8_t hi = (uint8_t)(color >> 8), lo = (uint8_t)color;
    uint8_t line[64 * 2];
    for (int i = 0; i < 64; i++) { line[2*i] = hi; line[2*i+1] = lo; }

    cs_sel(true);
    dc_set(true);
    long pixels = (long)w * h;
    while (pixels > 0) {
        int chunk = pixels > 64 ? 64 : (int)pixels;
        spi_write_sw(line, (size_t)(chunk * 2));
        pixels -= chunk;
    }
    cs_sel(false);
}

void tft_fill_screen(uint16_t color) {
    tft_fill_rect(0, 0, TFT_W, TFT_H, color);
}

/* ---------------- 5x7 font (column bytes, bit0 = top row) ----------------
 * Covers the characters the UI uses. Unknown chars render as blank. If a glyph
 * looks wrong, drop in Adafruit-GFX's glcdfont table instead. */
typedef struct { char c; uint8_t col[5]; } glyph_t;
static const glyph_t FONT[] = {
    {' ', {0x00,0x00,0x00,0x00,0x00}},
    {'0', {0x3E,0x51,0x49,0x45,0x3E}}, {'1', {0x00,0x42,0x7F,0x40,0x00}},
    {'2', {0x42,0x61,0x51,0x49,0x46}}, {'3', {0x21,0x41,0x45,0x4B,0x31}},
    {'4', {0x18,0x14,0x12,0x7F,0x10}}, {'5', {0x27,0x45,0x45,0x45,0x39}},
    {'6', {0x3C,0x4A,0x49,0x49,0x30}}, {'7', {0x01,0x71,0x09,0x05,0x03}},
    {'8', {0x36,0x49,0x49,0x49,0x36}}, {'9', {0x06,0x49,0x49,0x29,0x1E}},
    {':', {0x00,0x36,0x36,0x00,0x00}}, {'-', {0x08,0x08,0x08,0x08,0x08}},
    {'.', {0x00,0x60,0x60,0x00,0x00}}, {'%', {0x23,0x13,0x08,0x64,0x62}},
    {'/', {0x20,0x10,0x08,0x04,0x02}},
    {'A', {0x7E,0x11,0x11,0x11,0x7E}}, {'B', {0x7F,0x49,0x49,0x49,0x36}},
    {'C', {0x3E,0x41,0x41,0x41,0x22}}, {'D', {0x7F,0x41,0x41,0x22,0x1C}},
    {'E', {0x7F,0x49,0x49,0x49,0x41}}, {'F', {0x7F,0x09,0x09,0x09,0x01}},
    {'G', {0x3E,0x41,0x49,0x49,0x7A}}, {'H', {0x7F,0x08,0x08,0x08,0x7F}},
    {'I', {0x00,0x41,0x7F,0x41,0x00}}, {'J', {0x20,0x40,0x41,0x3F,0x01}},
    {'K', {0x7F,0x08,0x14,0x22,0x41}}, {'L', {0x7F,0x40,0x40,0x40,0x40}},
    {'M', {0x7F,0x02,0x0C,0x02,0x7F}}, {'N', {0x7F,0x04,0x08,0x10,0x7F}},
    {'O', {0x3E,0x41,0x41,0x41,0x3E}}, {'P', {0x7F,0x09,0x09,0x09,0x06}},
    {'Q', {0x3E,0x41,0x51,0x21,0x5E}}, {'R', {0x7F,0x09,0x19,0x29,0x46}},
    {'S', {0x46,0x49,0x49,0x49,0x31}}, {'T', {0x01,0x01,0x7F,0x01,0x01}},
    {'U', {0x3F,0x40,0x40,0x40,0x3F}}, {'V', {0x1F,0x20,0x40,0x20,0x1F}},
    {'W', {0x3F,0x40,0x38,0x40,0x3F}}, {'X', {0x63,0x14,0x08,0x14,0x63}},
    {'Y', {0x07,0x08,0x70,0x08,0x07}}, {'Z', {0x61,0x51,0x49,0x45,0x43}},
};

static const uint8_t *glyph_for(char c) {
    for (size_t i = 0; i < sizeof(FONT)/sizeof(FONT[0]); i++) {
        if (FONT[i].c == c) return FONT[i].col;
    }
    return FONT[0].col; /* space */
}

void tft_draw_char(int x, int y, char c, uint16_t color, uint16_t bg, int scale) {
    if (scale < 1) scale = 1;
    const uint8_t *g = glyph_for(c);
    for (int col = 0; col < 6; col++) {              /* 5 cols + 1 spacing */
        uint8_t bits = (col < 5) ? g[col] : 0x00;
        for (int row = 0; row < 7; row++) {
            uint16_t px = (bits >> row) & 1 ? color : bg;
            tft_fill_rect(x + col * scale, y + row * scale, scale, scale, px);
        }
    }
}

void tft_draw_string(int x, int y, const char *s, uint16_t color, uint16_t bg, int scale) {
    if (scale < 1) scale = 1;
    int cx = x;
    for (; *s; s++) {
        char c = *s;
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A'); /* font is uppercase only */
        tft_draw_char(cx, y, c, color, bg, scale);
        cx += 6 * scale;
    }
}
