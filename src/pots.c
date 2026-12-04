#include "pots.h"
#include "hw_config.h"
#include "midi_usb.h"
#include "hardware/adc.h"

/* CC number for a pot = POT_CC_BASE + its ADC channel, so channel 3 -> CC4 and
 * channel 4 -> CC5 (matches the Mixxx mapping). */
#define POT_CC_BASE   1

/* Only resend when the 7-bit value moves by more than this. 0 = every change. */
#define POT_DEADBAND  1

/* ADC channels that ACTUALLY have a pot wired. Unwired ADC pins float and spam
 * jittery CCs, so we read only these. Channel N is physical GPIO(ADC_POT_GPIO_BASE + N).
 * Right now: 2 sliders on GPIO43 (ch3 -> CC4) and GPIO44 (ch4 -> CC5).
 * Wire more pots later? Just add their channel numbers here. */
static const uint8_t POT_CHANNELS[] = { 0, 1, 2, 3, 4, 5 };
#define POT_COUNT (sizeof(POT_CHANNELS) / sizeof(POT_CHANNELS[0]))

static uint8_t last_val[8];   /* indexed by ADC channel 0..7 */

static inline uint8_t abs_diff(uint8_t a, uint8_t b) {
    return (a > b) ? (uint8_t)(a - b) : (uint8_t)(b - a);
}

void pots_init(void) {
    adc_init();
    for (unsigned i = 0; i < 8; i++) last_val[i] = 0xFF;   /* force first send */
    for (unsigned k = 0; k < POT_COUNT; k++) {
        adc_gpio_init(ADC_POT_GPIO_BASE + POT_CHANNELS[k]);
    }
}

void pots_task(void) {
    for (unsigned k = 0; k < POT_COUNT; k++) {
        uint8_t ch = POT_CHANNELS[k];
        adc_select_input(ch);                /* ADC channel ch */
        uint16_t raw = adc_read();           /* 0..4095 (12-bit) */
        uint8_t value = (uint8_t)(raw >> 5); /* -> 0..127 (7-bit) */
        if (last_val[ch] == 0xFF || abs_diff(value, last_val[ch]) > POT_DEADBAND) {
            midi_send_cc((uint8_t)(POT_CC_BASE + ch), value);
            last_val[ch] = value;
        }
    }
}

uint8_t pots_last_value(uint8_t index) {
    if (index >= 8) return 0;
    uint8_t v = last_val[index];
    return (v == 0xFF) ? 0 : v;
}
