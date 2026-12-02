#ifndef HW_CONFIG_H
#define HW_CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "hardware/spi.h"

/* ---------------- SD Card SPI Pins (Update to match Proton wiring) ---------------- */
#define SD_SPI_INST         spi0
#define SD_SPI_SCK_PIN      2
#define SD_SPI_MOSI_PIN     3
#define SD_SPI_MISO_PIN     4
#define SD_SPI_CS_PIN       5
#define SD_SPI_BAUD_SLOW    (400 * 1000)       /* 400 kHz for SD init */
#define SD_SPI_BAUD_FAST    (12 * 1000 * 1000) /* 12 MHz for data reads */

/* ---------------- Audio PWM Output Pin (Update to match Proton wiring) ------------- */
#define AUDIO_PWM_PIN       6

/* ---------------- no-OS-FatFS Required Hardware Callbacks ----------------------- */
size_t sd_get_num(void);
void *sd_get_by_num(size_t num);
size_t spi_get_num(void);
void *spi_get_by_num(size_t num);

#endif /* HW_CONFIG_H */