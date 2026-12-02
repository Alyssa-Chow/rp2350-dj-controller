#include "hw_config.h"

// RP2350B SPI bus configuration (Adafruit 4682: 3.3V logic, onboard pull-ups)
static spi_t spi = {
    .hw_inst = spi0,
    .miso_gpio = 16,               // Adafruit SO
    .mosi_gpio = 19,               // Adafruit SI
    .sck_gpio  = 18,               // Adafruit CLK
    .baud_rate = 12 * 1000 * 1000, // 12 MHz SPI clock
    .no_miso_gpio_pull_up = true,
};

static sd_spi_if_t spi_if = {
    .spi = &spi,
    .ss_gpio = 17,                 // Adafruit CS
};

static sd_card_t sd_card = {
    .type = SD_IF_SPI,
    .spi_if_p = &spi_if,

    // Adafruit DET pin: HIGH when inserted, GND when empty, with 4.7k pull-up on board
    .use_card_detect = true,
    .card_detect_gpio = 20,        // Adafruit DET (set use_card_detect = false if unused)
    .card_detected_true = 1,
    .card_detect_use_pull = false,
};

size_t sd_get_num(void) {
    return 1;
}

sd_card_t *sd_get_by_num(size_t num) {
    return (num == 0) ? &sd_card : NULL;
}