// objective 4 test - tft over spi.
// cycles the dj modes on the display, drawing the banner and six bars.
// build_src_filter compiles only this + tft.c.

#include "pico/stdlib.h"
#include "tft.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    stdio_init_all();            // uart debug
    sleep_ms(300);
    printf("\nObjective 4: TFT test\n");

    tft_init();
    printf("TFT init done\n");

    const char *modes[]      = { "HOTCUE", "LOOP", "FX", "MIXER" };
    const uint16_t banners[] = { TFT_BLUE, TFT_GREEN, TFT_MAGENTA, TFT_ORANGE };
    int m = 0;

    while (true) {
        // mode banner
        tft_fill_rect(0, 0, TFT_W, 48, banners[m]);
        char line[24];
        strcpy(line, "MODE: ");
        strncat(line, modes[m], sizeof(line) - strlen(line) - 1);
        tft_draw_string(10, 14, line, TFT_BLACK, banners[m], 3);

        // six bars with fake values
        tft_fill_rect(0, 48, TFT_W, TFT_H - 48, TFT_BLACK);
        const int top = 70, maxh = 158;
        for (int i = 0; i < 6; i++) {
            int x = 12 + i * 50;
            int v = (i * 23 + m * 17) % 128;      // some varying value
            int fh = v * maxh / 127;
            tft_fill_rect(x, top, 40, maxh, TFT_GREY);
            if (fh > 0) tft_fill_rect(x, top + maxh - fh, 40, fh, TFT_GREEN);
        }

        printf("Mode -> %s\n", modes[m]);
        m = (m + 1) % 4;
        sleep_ms(1500);
    }
}
