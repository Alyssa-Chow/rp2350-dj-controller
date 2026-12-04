#ifndef HW_CONFIG_H
#define HW_CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "hardware/spi.h"
#include "hardware/i2c.h"

/* ============================================================================
 * Voltage Drop - central pin map (RP2350B "Proton")
 *
 * One place for every pin. Confirm each against the actual Proton pinout and
 * your PCB before building. No two peripherals share a pin here.
 *
 *   Peripheral        Bus / pins
 *   ----------------  -----------------------------------------------------
 *   Debug console     UART0  TX=GPIO0  RX=GPIO1      (picoprobe reads this)
 *   SD card           SPI0   SCK=2 MOSI=3 MISO=4 CS=5
 *   Audio out         PWM    GPIO6  -> RC low-pass -> amp -> speaker
 *   NeoTrellis        I2C0   SDA=28 SCL=29  INT=30   (Alyssa's tested wiring)
 *   TFT display       SPI1   SCK=10 MOSI=11 MISO=12 CS=13 DC=14 RST=15 BL=16
 *   Pots (ADC)        ADC0..5 on GPIO40..45  (RP2350B ADC pins are GPIO40-47)
 * ========================================================================== */

/* ---------------- SD Card (SPI0) ---------------- */
#define SD_SPI_INST         spi0
#define SD_SPI_SCK_PIN      2
#define SD_SPI_MOSI_PIN     3
#define SD_SPI_MISO_PIN     4
#define SD_SPI_CS_PIN       5
#define SD_SPI_BAUD_SLOW    (400 * 1000)        /* 400 kHz for SD init */
#define SD_SPI_BAUD_FAST    (12 * 1000 * 1000)  /* 12 MHz for data reads */

/* ---------------- Audio PWM output ----------------
 * GPIO6 -> RC low-pass -> amp -> external speaker. The WAV player on core1
 * drives this pin to play tracks read from the SD card. */
#define AUDIO_PWM_PIN       6

/* ---------------- NeoTrellis (I2C0) - Alyssa's tested wiring ---------------- */
#define TRELLIS_I2C_INST    i2c0
#define TRELLIS_SDA_PIN     28
#define TRELLIS_SCL_PIN     29
#define TRELLIS_INT_PIN     30
/* Note: the driver itself fixes the I2C speed (100 kHz) and address (0x2E). */

/* ---------------- TFT display (software / bit-bang SPI) ----------------
 * Driven by bit-banging in tft.c, so these can be ANY free GPIOs - they do NOT
 * have to be hardware-SPI pins. Wired on GPIO31-36. MISO is not used. */
#define TFT_SCK_PIN         31
#define TFT_MOSI_PIN        32
#define TFT_CS_PIN          33
#define TFT_DC_PIN          34
#define TFT_RST_PIN         35
#define TFT_BL_PIN          36      /* backlight; firmware drives it high */

/* ---------------- Potentiometers (ADC) ----------------
 * On the RP2350B, ADC0..7 are GPIO40..47. adc_select_input(n) selects ADCn,
 * which is physical pin GPIO(40+n). If your board is RP2350A, ADC0..3 are
 * GPIO26..29 instead - change ADC_POT_GPIO_BASE to 26.
 */
#define ADC_POT_GPIO_BASE   40      /* GPIO of ADC channel 0 (40 on RP2350B, 26 on A) */
#define NUM_POTS            6       /* 4 rotary + 2 slide (set to your count) */

/* ---------------- no-OS-FatFS required callbacks ---------------- */
size_t sd_get_num(void);
void *sd_get_by_num(size_t num);
size_t spi_get_num(void);
void *spi_get_by_num(size_t num);

#endif /* HW_CONFIG_H */
