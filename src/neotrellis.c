#include "neotrellis.h"
#include "hw_config.h"
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include <stdio.h>
#include <string.h>

/* ===== seesaw register map (from the seesaw datasheet) ===== */
#define SEESAW_STATUS_BASE        0x00
#define SEESAW_STATUS_HW_ID       0x01
#define SEESAW_STATUS_SWRST       0x7F
#define SEESAW_HW_ID_SAMD09       0x55   /* NeoTrellis uses the SAMD09 seesaw */

#define SEESAW_NEOPIXEL_BASE      0x0E
#define SEESAW_NEOPIXEL_PIN       0x01
#define SEESAW_NEOPIXEL_SPEED     0x02
#define SEESAW_NEOPIXEL_BUF_LEN   0x03
#define SEESAW_NEOPIXEL_BUF       0x04
#define SEESAW_NEOPIXEL_SHOW      0x05

#define SEESAW_KEYPAD_BASE        0x10
#define SEESAW_KEYPAD_EVENT       0x01
#define SEESAW_KEYPAD_INTENSET    0x02
#define SEESAW_KEYPAD_COUNT       0x04
#define SEESAW_KEYPAD_FIFO        0x10

#define EDGE_FALLING              2
#define EDGE_RISING               3

#define NEOPIXEL_SEESAW_PIN       3      /* internal seesaw pin driving the LEDs */
#define NUM_PIXELS                16
#define PIXEL_BUF_BYTES           (NUM_PIXELS * 3)  /* 48, GRB */

#define SEESAW_READ_DELAY_US      500    /* seesaw needs time between reg-select and read */

static uint8_t pix_buf[PIXEL_BUF_BYTES];   /* staged colours, GRB order */

/* ---- logical key (0..15, row-major) <-> seesaw key number ---- */
static inline uint8_t logical_to_seesaw(uint8_t x) { return (uint8_t)((x / 4) * 8 + (x % 4)); }
static inline uint8_t seesaw_to_logical(uint8_t x) { return (uint8_t)((x / 8) * 4 + (x % 8)); }

/* ---- low-level seesaw I2C ---- */
static bool seesaw_write(uint8_t base, uint8_t reg, const uint8_t *data, uint8_t len) {
    uint8_t buf[2 + 20];
    if (len > 20) return false;
    buf[0] = base;
    buf[1] = reg;
    if (data && len) memcpy(buf + 2, data, len);
    int w = i2c_write_blocking(TRELLIS_I2C_INST, TRELLIS_I2C_ADDR, buf, (size_t)(2 + len), false);
    return w == (int)(2 + len);
}

static bool seesaw_read(uint8_t base, uint8_t reg, uint8_t *out, uint8_t len) {
    uint8_t sel[2] = { base, reg };
    if (i2c_write_blocking(TRELLIS_I2C_INST, TRELLIS_I2C_ADDR, sel, 2, false) != 2) {
        return false;
    }
    sleep_us(SEESAW_READ_DELAY_US);
    return i2c_read_blocking(TRELLIS_I2C_INST, TRELLIS_I2C_ADDR, out, len, false) == (int)len;
}

/* ===== public API ===== */
bool neotrellis_init(void) {
    /* I2C bus */
    i2c_init(TRELLIS_I2C_INST, TRELLIS_I2C_BAUD);
    gpio_set_function(TRELLIS_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(TRELLIS_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(TRELLIS_SDA_PIN);   /* board has its own pull-ups; harmless */
    gpio_pull_up(TRELLIS_SCL_PIN);

    /* INT pin: seesaw drives it LOW on an event, HIGH when idle */
    gpio_init(TRELLIS_INT_PIN);
    gpio_set_dir(TRELLIS_INT_PIN, GPIO_IN);
    gpio_pull_up(TRELLIS_INT_PIN);

    sleep_ms(50);                               /* let the seesaw power up */

    /* Software reset, then wait for it to reboot */
    uint8_t ff = 0xFF;
    seesaw_write(SEESAW_STATUS_BASE, SEESAW_STATUS_SWRST, &ff, 1);
    sleep_ms(500);

    /* Status check (course: not obviously critical, but do it anyway) */
    uint8_t hw_id = 0;
    if (seesaw_read(SEESAW_STATUS_BASE, SEESAW_STATUS_HW_ID, &hw_id, 1)) {
        printf("NeoTrellis seesaw HW ID = 0x%02X (expect 0x%02X)\n", hw_id, SEESAW_HW_ID_SAMD09);
    } else {
        printf("NeoTrellis: no I2C response at 0x%02X - check wiring/address\n", TRELLIS_I2C_ADDR);
        return false;
    }

    /* NeoPixel setup */
    uint8_t pin = NEOPIXEL_SEESAW_PIN;
    seesaw_write(SEESAW_NEOPIXEL_BASE, SEESAW_NEOPIXEL_PIN, &pin, 1);
    uint8_t speed = 1;  /* 1 = 800 kHz */
    seesaw_write(SEESAW_NEOPIXEL_BASE, SEESAW_NEOPIXEL_SPEED, &speed, 1);
    uint8_t len_be[2] = { (uint8_t)(PIXEL_BUF_BYTES >> 8), (uint8_t)(PIXEL_BUF_BYTES & 0xFF) };
    seesaw_write(SEESAW_NEOPIXEL_BASE, SEESAW_NEOPIXEL_BUF_LEN, len_be, 2);

    /* Keypad: enable press (rising) + release (falling) on all 16 keys */
    for (uint8_t k = 0; k < NUM_PIXELS; k++) {
        uint8_t sk = logical_to_seesaw(k);
        uint8_t rising[2]  = { sk, (uint8_t)((1 << (EDGE_RISING + 1)) | 1) };   /* 0x11 */
        uint8_t falling[2] = { sk, (uint8_t)((1 << (EDGE_FALLING + 1)) | 1) };  /* 0x09 */
        seesaw_write(SEESAW_KEYPAD_BASE, SEESAW_KEYPAD_EVENT, rising, 2);
        seesaw_write(SEESAW_KEYPAD_BASE, SEESAW_KEYPAD_EVENT, falling, 2);
    }
    uint8_t one = 1;
    seesaw_write(SEESAW_KEYPAD_BASE, SEESAW_KEYPAD_INTENSET, &one, 1);  /* enable INT */

    /* Clear LEDs */
    memset(pix_buf, 0, sizeof(pix_buf));
    neotrellis_show();
    return true;
}

bool neotrellis_interrupt_pending(void) {
    return gpio_get(TRELLIS_INT_PIN) == 0;   /* active-low */
}

int neotrellis_read_events(trellis_event_t *out, int max_events) {
    uint8_t count = 0;
    if (!seesaw_read(SEESAW_KEYPAD_BASE, SEESAW_KEYPAD_COUNT, &count, 1)) {
        return 0;
    }
    if (count == 0) return 0;
    if (count > 8) count = 8;                 /* FIFO depth */
    if (count > max_events) count = (uint8_t)max_events;

    /* Standard seesaw: one byte per event. If your course's firmware returns
     * 4 bytes per event (see the guide), read count*4 bytes and step by 4. */
    uint8_t fifo[8];
    if (!seesaw_read(SEESAW_KEYPAD_BASE, SEESAW_KEYPAD_FIFO, fifo, count)) {
        return 0;
    }

    int n = 0;
    for (uint8_t i = 0; i < count; i++) {
        uint8_t b = fifo[i];
        uint8_t sk = (uint8_t)(b >> 2);       /* seesaw key number */
        uint8_t edge = (uint8_t)(b & 0x03);
        out[n].key = seesaw_to_logical(sk);   /* 0..15 */
        out[n].pressed = (edge == EDGE_RISING);
        n++;
    }
    return n;
}

void neotrellis_set_pixel(uint8_t key, uint8_t r, uint8_t g, uint8_t b) {
    if (key >= NUM_PIXELS) return;
    uint16_t off = (uint16_t)key * 3;
    pix_buf[off + 0] = g;   /* NeoTrellis NeoPixels are GRB - swap if colours look wrong */
    pix_buf[off + 1] = r;
    pix_buf[off + 2] = b;
}

void neotrellis_fill(uint8_t r, uint8_t g, uint8_t b) {
    for (uint8_t k = 0; k < NUM_PIXELS; k++) neotrellis_set_pixel(k, r, g, b);
}

void neotrellis_show(void) {
    const uint8_t CHUNK = 16;
    for (uint16_t off = 0; off < PIXEL_BUF_BYTES; off += CHUNK) {
        uint8_t n = (uint8_t)((PIXEL_BUF_BYTES - off > CHUNK) ? CHUNK : (PIXEL_BUF_BYTES - off));
        uint8_t payload[2 + 16];
        payload[0] = (uint8_t)(off >> 8);
        payload[1] = (uint8_t)(off & 0xFF);
        memcpy(payload + 2, pix_buf + off, n);
        seesaw_write(SEESAW_NEOPIXEL_BASE, SEESAW_NEOPIXEL_BUF, payload, (uint8_t)(2 + n));
    }
    seesaw_write(SEESAW_NEOPIXEL_BASE, SEESAW_NEOPIXEL_SHOW, NULL, 0);
}
