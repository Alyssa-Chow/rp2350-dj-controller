#include "hw_config.h"
#include "pico/stdlib.h"
#include "hardware/spi.h"

/*
 * Note: Depending on your exact no-OS-FatFS commit in lib/no-OS-FatFS,
 * spi_t and sd_card_t are defined in sd_card.h / spi.h / hw_config.h.
 * If your local no-OS-FatFS uses different struct member names, run the
 * Select-String check below and adjust the designated initializers here.
 */
#include "sd_card.h"
#include "spi.h"

static spi_t g_spi = {
    .hw_inst = SD_SPI_INST,
    .sck_gpio = SD_SPI_SCK_PIN,
    .mosi_gpio = SD_SPI_MOSI_PIN,
    .miso_gpio = SD_SPI_MISO_PIN,
    .baud_rate = SD_SPI_BAUD_FAST
};

static sd_card_t g_sd_card = {
    .pcName = "0:",
    .spi = &g_spi,
    .ss_gpio = SD_SPI_CS_PIN,
    .use_card_detect = false
};

size_t sd_get_num(void) {
    return 1;
}

void *sd_get_by_num(size_t num) {
    if (num == 0) {
        return &g_sd_card;
    }
    return NULL;
}

size_t spi_get_num(void) {
    return 1;
}

void *spi_get_by_num(size_t num) {
    if (num == 0) {
        return &g_spi;
    }
    return NULL;
}