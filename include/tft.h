#ifndef VD_TFT_H
#define VD_TFT_H

#include <stdint.h>

/* Minimal TFT driver over SPI1. Written for an ILI9341 (240x320) controller,
 * the most common one on these lab kits. If your panel is ST7789 or ST7735 the
 * init sequence and the column/row offsets differ - swap TFT_INIT_* below or
 * tell me the controller and I'll adjust.
 *
 * Landscape orientation: width 320, height 240. */

#define TFT_W 320
#define TFT_H 240

/* RGB565 colours */
#define TFT_BLACK   0x0000
#define TFT_WHITE   0xFFFF
#define TFT_RED     0xF800
#define TFT_GREEN   0x07E0
#define TFT_BLUE    0x001F
#define TFT_YELLOW  0xFFE0
#define TFT_CYAN    0x07FF
#define TFT_MAGENTA 0xF81F
#define TFT_ORANGE  0xFD20
#define TFT_GREY    0x8410

static inline uint16_t tft_rgb(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void tft_init(void);
void tft_fill_screen(uint16_t color);
void tft_fill_rect(int x, int y, int w, int h, uint16_t color);

/* 5x7 font. scale 1 = 5x7 px, scale 2 = 10x14, etc. */
void tft_draw_char(int x, int y, char c, uint16_t color, uint16_t bg, int scale);
void tft_draw_string(int x, int y, const char *s, uint16_t color, uint16_t bg, int scale);

#endif /* VD_TFT_H */
