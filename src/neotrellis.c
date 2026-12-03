// neotrellis.c — Adafruit NeoTrellis (seesaw) driver for RP2350 / Pico SDK
//
// Author: Alyssa (origin/neotrellis-i2c) — tested, working driver.
//
// seesaw protocol in one paragraph:
//   WRITE: send [module_base, function_reg, data...] in one I2C write.
//   READ:  send [module_base, function_reg], wait a few hundred us so seesaw
//          can prepare the answer, then do a separate I2C read of N bytes.
// Register map is from the Adafruit_seesaw library (Adafruit_seesaw.h).

#include "neotrellis.h"
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"

// ---- seesaw module bases -------------------------------------------------
#define SS_STATUS_BASE      0x00
#define SS_NEOPIXEL_BASE    0x0E
#define SS_KEYPAD_BASE      0x10

// STATUS functions
#define SS_STATUS_HW_ID     0x01
#define SS_STATUS_SWRST     0x7F
#define SS_HW_ID_SAMD09     0x55   // NeoTrellis uses a SAMD09

// NEOPIXEL functions
#define SS_NEO_PIN          0x01
#define SS_NEO_SPEED        0x02
#define SS_NEO_BUF_LENGTH   0x03
#define SS_NEO_BUF          0x04
#define SS_NEO_SHOW         0x05
#define NEO_PIN_ON_SEESAW   3      // internal to the seesaw, NOT a Proton pin

// KEYPAD functions
#define SS_KEYPAD_EVENT     0x01
#define SS_KEYPAD_INTENSET  0x02
#define SS_KEYPAD_COUNT     0x04
#define SS_KEYPAD_FIFO      0x10

// Edge codes (2 low bits of an event, and used when enabling events)
#define EDGE_FALLING        2      // release
#define EDGE_RISING         3      // press

// Bytes per FIFO event. The Adafruit library reads 1 byte per event.
// Course notes say 4 (first byte meaningful). If presses decode wrong or
// you see phantom events, change this to 4.
#define NEOTRELLIS_EVENT_BYTES 1

#define READ_DELAY_US       500
#define FIFO_DELAY_US       1000
#define I2C_TIMEOUT_US      50000   // seesaw clock-stretches; be generous
#define PIXEL_BYTES         (NEOTRELLIS_NUM_PADS * 3)   // 48
#define NEO_CHUNK           24     // pixel bytes per I2C write (keep < 32 total)

static i2c_inst_t *s_i2c;
static uint        s_int_pin;
static uint8_t     s_brightness = 40;
static uint8_t     s_pixels[PIXEL_BYTES];   // GRB order, what seesaw expects

// ---- low-level seesaw helpers -------------------------------------------

static bool ss_write(uint8_t base, uint8_t reg, const uint8_t *data, size_t len) {
    uint8_t buf[2 + 32];
    if (len > 32) return false;
    buf[0] = base;
    buf[1] = reg;
    if (len) memcpy(&buf[2], data, len);
    int n = i2c_write_timeout_us(s_i2c, NEOTRELLIS_ADDR, buf, 2 + len, false, I2C_TIMEOUT_US);
    return n == (int)(2 + len);
}

static bool ss_write8(uint8_t base, uint8_t reg, uint8_t value) {
    return ss_write(base, reg, &value, 1);
}

static bool ss_read(uint8_t base, uint8_t reg, uint8_t *out, size_t len, uint32_t delay_us) {
    uint8_t cmd[2] = { base, reg };
    if (i2c_write_timeout_us(s_i2c, NEOTRELLIS_ADDR, cmd, 2, false, I2C_TIMEOUT_US) != 2)
        return false;
    sleep_us(delay_us);
    return i2c_read_timeout_us(s_i2c, NEOTRELLIS_ADDR, out, len, false, I2C_TIMEOUT_US) == (int)len;
}

// seesaw key numbers are not 0..15: rows are spaced by 8.
// pad 0..15 (row-major)  <->  key {0,1,2,3, 8,9,10,11, 16,...,19, 24,...,27}
static inline uint8_t pad_to_key(uint8_t pad) { return (uint8_t)((pad / 4) * 8 + (pad % 4)); }

static inline int key_to_pad(uint8_t key) {
    if ((key % 8) > 3 || key > 27) return -1;   // not a real pad
    return (key / 8) * 4 + (key % 8);
}

// ---- public API ----------------------------------------------------------

bool neotrellis_init(i2c_inst_t *i2c, uint sda_pin, uint scl_pin, uint int_pin) {
    s_i2c = i2c;
    s_int_pin = int_pin;

    // I2C at 100 kHz. The NeoTrellis has its own pull-ups to 3.3 V.
    i2c_init(s_i2c, 100 * 1000);
    gpio_set_function(sda_pin, GPIO_FUNC_I2C);
    gpio_set_function(scl_pin, GPIO_FUNC_I2C);
    gpio_pull_up(sda_pin);   // RP2350 pads default to pull-down; don't fight the board's pull-ups
    gpio_pull_up(scl_pin);

    // INT is active-low; idle high.
    gpio_init(int_pin);
    gpio_set_dir(int_pin, GPIO_IN);
    gpio_pull_up(int_pin);

    // 1. Let seesaw boot.
    sleep_ms(50);

    // 2. Software reset, then give it time to come back.
    ss_write8(SS_STATUS_BASE, SS_STATUS_SWRST, 0xFF);
    sleep_ms(100);

    // 3. Status check: HW ID should read 0x55 (SAMD09).
    uint8_t hw_id = 0;
    if (!ss_read(SS_STATUS_BASE, SS_STATUS_HW_ID, &hw_id, 1, READ_DELAY_US)) return false;
    if (hw_id != SS_HW_ID_SAMD09) return false;

    // 4-5. NeoPixels: which seesaw pin, 800 kHz, buffer = 16 * 3 = 48 bytes.
    ss_write8(SS_NEOPIXEL_BASE, SS_NEO_PIN, NEO_PIN_ON_SEESAW);
    ss_write8(SS_NEOPIXEL_BASE, SS_NEO_SPEED, 1);
    uint8_t len_be[2] = { 0, PIXEL_BYTES };      // big-endian uint16
    ss_write(SS_NEOPIXEL_BASE, SS_NEO_BUF_LENGTH, len_be, 2);

    // 6. Status check again (course found init unreliable without it).
    ss_read(SS_STATUS_BASE, SS_STATUS_HW_ID, &hw_id, 1, READ_DELAY_US);

    // Keypad: enable press + release events on every pad.
    // Event byte = [key, flags]; flags bit0 = enable, bit(1+edge) = edge.
    for (uint8_t pad = 0; pad < NEOTRELLIS_NUM_PADS; pad++) {
        uint8_t rise[2] = { pad_to_key(pad), (uint8_t)(0x01 | (1u << (1 + EDGE_RISING))) };
        uint8_t fall[2] = { pad_to_key(pad), (uint8_t)(0x01 | (1u << (1 + EDGE_FALLING))) };
        ss_write(SS_KEYPAD_BASE, SS_KEYPAD_EVENT, rise, 2);
        ss_write(SS_KEYPAD_BASE, SS_KEYPAD_EVENT, fall, 2);
    }
    // Make seesaw pull INT low when the FIFO has events.
    ss_write8(SS_KEYPAD_BASE, SS_KEYPAD_INTENSET, 0x01);

    // Drain anything left over from power-up, start dark.
    neotrellis_event_t junk[8];
    while (neotrellis_pending() && neotrellis_read_events(junk, 8) > 0) {}
    neotrellis_fill(0, 0, 0);
    return neotrellis_show();
}

void neotrellis_set_brightness(uint8_t brightness) { s_brightness = brightness; }

void neotrellis_set_pixel(uint8_t pad, uint8_t r, uint8_t g, uint8_t b) {
    if (pad >= NEOTRELLIS_NUM_PADS) return;
    uint8_t *p = &s_pixels[pad * 3];
    p[0] = (uint8_t)((g * s_brightness) / 255);   // seesaw NeoPixels are GRB
    p[1] = (uint8_t)((r * s_brightness) / 255);
    p[2] = (uint8_t)((b * s_brightness) / 255);
}

void neotrellis_fill(uint8_t r, uint8_t g, uint8_t b) {
    for (uint8_t i = 0; i < NEOTRELLIS_NUM_PADS; i++) neotrellis_set_pixel(i, r, g, b);
}

bool neotrellis_show(void) {
    // 7. Write the pixel buffer in chunks: [offset_hi, offset_lo, bytes...]
    for (uint16_t off = 0; off < PIXEL_BYTES; off += NEO_CHUNK) {
        uint16_t n = (PIXEL_BYTES - off < NEO_CHUNK) ? (PIXEL_BYTES - off) : NEO_CHUNK;
        uint8_t buf[2 + NEO_CHUNK];
        buf[0] = (uint8_t)(off >> 8);
        buf[1] = (uint8_t)(off & 0xFF);
        memcpy(&buf[2], &s_pixels[off], n);
        if (!ss_write(SS_NEOPIXEL_BASE, SS_NEO_BUF, buf, 2 + n)) return false;
    }
    // 8. SHOW latches the buffer onto the LEDs.
    return ss_write(SS_NEOPIXEL_BASE, SS_NEO_SHOW, NULL, 0);
}

bool neotrellis_pending(void) { return !gpio_get(s_int_pin); }

int neotrellis_read_events(neotrellis_event_t *out, int max) {
    uint8_t count = 0;
    if (!ss_read(SS_KEYPAD_BASE, SS_KEYPAD_COUNT, &count, 1, READ_DELAY_US)) return 0;
    if (count == 0) return 0;
    if (count > 8) count = 8;                       // FIFO holds 8

    uint8_t raw[8 * NEOTRELLIS_EVENT_BYTES];
    if (!ss_read(SS_KEYPAD_BASE, SS_KEYPAD_FIFO, raw, count * NEOTRELLIS_EVENT_BYTES, FIFO_DELAY_US))
        return 0;

    int n = 0;
    for (int i = 0; i < count && n < max; i++) {
        uint8_t b = raw[i * NEOTRELLIS_EVENT_BYTES];   // only the first byte matters
        uint8_t edge = b & 0x03;
        int pad = key_to_pad(b >> 2);
        if (pad < 0) continue;                          // padding / garbage
        if (edge != EDGE_RISING && edge != EDGE_FALLING) continue;
        out[n].pad = (uint8_t)pad;
        out[n].pressed = (edge == EDGE_RISING);
        n++;
    }
    return n;
}
