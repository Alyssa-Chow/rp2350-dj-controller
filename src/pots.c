#include "pots.h"
#include "hw_config.h"
#include "midi_usb.h"
#include "hardware/adc.h"

// cc number for a pot = POT_CC_BASE + its adc channel (ch3 -> cc4, ch4 -> cc5)
#define POT_CC_BASE   1

// resend only when the 7-bit value moves more than this
#define POT_DEADBAND  1

// adc channels with a pot wired. unwired pins float and spam cc, so read only these.
// channel n = gpio(ADC_POT_GPIO_BASE + n)
static const uint8_t POT_CHANNELS[] = { 0, 1, 2, 3, 4, 5 };
#define POT_COUNT (sizeof(POT_CHANNELS) / sizeof(POT_CHANNELS[0]))

static uint8_t last_val[8];   // indexed by adc channel 0..7

static inline uint8_t abs_diff(uint8_t a, uint8_t b) {
    return (a > b) ? (uint8_t)(a - b) : (uint8_t)(b - a);
}

void pots_init(void) {
    adc_init();
    for (unsigned i = 0; i < 8; i++) last_val[i] = 0xFF;   // force first send
    for (unsigned k = 0; k < POT_COUNT; k++) {
        adc_gpio_init(ADC_POT_GPIO_BASE + POT_CHANNELS[k]);
    }
}

void pots_task(void) {
    for (unsigned k = 0; k < POT_COUNT; k++) {
        uint8_t ch = POT_CHANNELS[k];
        adc_select_input(ch);                // adc channel ch
        uint16_t raw = adc_read();           // 0..4095
        uint8_t value = (uint8_t)(raw >> 5); // -> 0..127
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
