/*
 * Hardware abstraction for the JTAG mux and WS2812 status LED.
 */

#include "ctrl_hw.h"
#include "dirtyJtagConfig.h"

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "ws2812.pio.h"

#define WS2812_PIO pio1
#define WS2812_SM  0

#define MUX_STABILIZATION_MS 1

static bool mux_enabled = false;
static uint ws2812_offset;

static void ws2812_hw_init(void) {
    pio_sm_claim(WS2812_PIO, WS2812_SM);
    ws2812_offset = pio_add_program(WS2812_PIO, &ws2812_program);
    ws2812_program_init(WS2812_PIO, WS2812_SM, ws2812_offset, PIN_NEOPIX);
}

void ctrl_init(void) {
    /* Set the output latch high before enabling the output driver so
     * MUX_EN never glitches low and leaves the JTAG pins hi-z. */
    gpio_init(PIN_MUX_EN);
    gpio_put(PIN_MUX_EN, 1);
    gpio_set_dir(PIN_MUX_EN, GPIO_OUT);

    gpio_init(PIN_MUX_SEL0);
    gpio_put(PIN_MUX_SEL0, 0);
    gpio_set_dir(PIN_MUX_SEL0, GPIO_OUT);

    gpio_init(PIN_MUX_SEL1);
    gpio_put(PIN_MUX_SEL1, 0);
    gpio_set_dir(PIN_MUX_SEL1, GPIO_OUT);

    mux_enabled = false;

    ws2812_hw_init();
    ctrl_reset_neopix();
}

bool ctrl_set_mux(uint8_t ch) {
    if (ch > 3 || mux_enabled) {
        return false;
    }

    /* Select lines encode channel as binary: 0=00, 1=01, 2=10, 3=11. */
    gpio_put(PIN_MUX_SEL0, ch & 0x1);
    gpio_put(PIN_MUX_SEL1, (ch >> 1) & 0x1);

    sleep_ms(MUX_STABILIZATION_MS);

    /* Active-low enable: pull low to connect the selected channel. */
    gpio_put(PIN_MUX_EN, 0);
    mux_enabled = true;
    return true;
}

void ctrl_reset_mux(void) {
    /* Active-low enable: drive high to disable the mux (hi-z). */
    gpio_put(PIN_MUX_EN, 1);
    mux_enabled = false;
}

void ctrl_set_neopix(uint32_t rgb) {
    uint8_t r = (rgb >> 16) & 0xFF;
    uint8_t g = (rgb >> 8) & 0xFF;
    uint8_t b = rgb & 0xFF;

    /* WS2812 expects GRB byte order, sent MSB first. */
    uint32_t grb = ((uint32_t)g << 16) | ((uint32_t)r << 8) | b;

    pio_sm_put_blocking(WS2812_PIO, WS2812_SM, grb << 8u);

    /* Wait for the 24-bit frame (~19.2 us) plus >50 us reset/latch time. */
    sleep_us(80);
}

void ctrl_reset_neopix(void) {
    ctrl_set_neopix(0);
}
