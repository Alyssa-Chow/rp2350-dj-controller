#ifndef HW_CONFIG_H
#define HW_CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "hardware/spi.h"
#include "hardware/i2c.h"

// central pin map (rp2350b "proton"). one place for every pin
//
//   debug uart   uart0  tx=0 rx=1  (picoprobe)
//   sd card      spi0   sck=2 mosi=3 miso=4 cs=5
//   audio out    pwm    gpio6 -> rc low-pass -> amp -> speaker
//   neotrellis   i2c0   sda=28 scl=29 int=30
//   tft          soft spi  sck=31 mosi=32 cs=33 dc=34 rst=35 bl=36
//   pots         adc0..5 on gpio40..45

// sd card (spi0)
#define SD_SPI_INST         spi0
#define SD_SPI_SCK_PIN      2
#define SD_SPI_MOSI_PIN     3
#define SD_SPI_MISO_PIN     4
#define SD_SPI_CS_PIN       5
#define SD_SPI_BAUD_SLOW    (400 * 1000)        // 400 khz for sd init
#define SD_SPI_BAUD_FAST    (12 * 1000 * 1000)  // 12 mhz for data

// audio pwm out: gpio6 -> rc low-pass -> amp -> speaker
#define AUDIO_PWM_PIN       6

// neotrellis (i2c0). driver fixes speed (100 khz) and address (0x2e)
#define TRELLIS_I2C_INST    i2c0
#define TRELLIS_SDA_PIN     28
#define TRELLIS_SCL_PIN     29
#define TRELLIS_INT_PIN     30

// tft display, bit-banged in tft.c so any gpios work. wired on gpio31-36
#define TFT_SCK_PIN         31
#define TFT_MOSI_PIN        32
#define TFT_CS_PIN          33
#define TFT_DC_PIN          34
#define TFT_RST_PIN         35
#define TFT_BL_PIN          36      // backlight, driven high

// pots (adc). channel n = gpio(ADC_POT_GPIO_BASE + n)
#define ADC_POT_GPIO_BASE   40      // adc0 on rp2350b
#define NUM_POTS            6       // tft draws this many bars

// no-os-fatfs required callbacks
size_t sd_get_num(void);
void *sd_get_by_num(size_t num);
size_t spi_get_num(void);
void *spi_get_by_num(size_t num);

#endif /* HW_CONFIG_H */
