#include "pots.h"
#include "hw_config.h"
#include "midi_usb.h"
#include "hardware/adc.h"

/* CC number for pot i (1-indexed so CC0 stays free). Change the mapping here
 * if Mixxx wants specific CCs. */
#define POT_CC_BASE   1

/* Only resend when the 7-bit value moves by more than this. 0 = every change. */
#define POT_DEADBAND  1

static uint8_t last_val[NUM_POTS];

static inline uint8_t abs_diff(uint8_t a, uint8_t b) {
    return (a > b) ? (uint8_t)(a - b) : (uint8_t)(b - a);
}

void pots_init(void) {
    adc_init();
    for (uint8_t i = 0; i < NUM_POTS; i++) {
        adc_gpio_init(ADC_POT_GPIO_BASE + i);   /* ADC channel i -> GPIO(base+i) */
        last_val[i] = 0xFF;                      /* force first send */
    }
}

void pots_task(void) {
    for (uint8_t i = 0; i < NUM_POTS; i++) {
        adc_select_input(i);                 /* ADC channel i */
        uint16_t raw = adc_read();           /* 0..4095 (12-bit) */
        uint8_t value = (uint8_t)(raw >> 5); /* -> 0..127 (7-bit) */

        if (last_val[i] == 0xFF || abs_diff(value, last_val[i]) > POT_DEADBAND) {
            midi_send_cc((uint8_t)(POT_CC_BASE + i), value);
            last_val[i] = value;
        }
    }
}

uint8_t pots_last_value(uint8_t index) {
    if (index >= NUM_POTS) return 0;
    uint8_t v = last_val[index];
    return (v == 0xFF) ? 0 : v;
}
