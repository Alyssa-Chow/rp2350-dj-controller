// Objective 4 test — TFT LCD over SPI.
// Minimal standalone demo: cycles through the DJ control modes on the display,
// drawing the mode banner and six parameter bars. Proves the SPI TFT GUI works.
//
// Build note: platformio.ini's build_src_filter compiles only this file + tft.c,
// so none of the integration code (USB, I2C, SD) is involved.

#include "pico/stdlib.h"
#include "tft.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    stdio_init_all();            // debug over UART (picoprobe)
    sleep_ms(300);
    printf("\nObjective 4: TFT test\n");

    tft_init();
    printf("TFT init done\n");

    const char *modes[]      = { "HOTCUE", "LOOP", "FX", "MIXER" };
    const uint16_t banners[] = { TFT_BLUE, TFT_GREEN, TFT_MAGENTA, TFT_ORANGE };
    int m = 0;

    while (true) {
        // Mode banner
        tft_fill_rect(0, 0, TFT_W, 48, banners[m]);
        char line[24];
        strcpy(line, "MODE: ");
        strncat(line, modes[m], sizeof(line) - strlen(line) - 1);
        tft_draw_string(10, 14, line, TFT_BLACK, banners[m], 3);

        // Six parameter bars (fake values, just to show the display works)
        tft_fill_rect(0, 48, TFT_W, TFT_H - 48, TFT_BLACK);
        const int top = 70, maxh = 158;
        for (int i = 0; i < 6; i++) {
            int x = 12 + i * 50;
            int v = (i * 23 + m * 17) % 128;      // some varying "pot" value
            int fh = v * maxh / 127;
            tft_fill_rect(x, top, 40, maxh, TFT_GREY);
            if (fh > 0) tft_fill_rect(x, top + maxh - fh, 40, fh, TFT_GREEN);
        }

        printf("Mode -> %s\n", modes[m]);
        m = (m + 1) % 4;
        sleep_ms(1500);
    }
}
