/*
 * Hardware abstraction for the JTAG mux and WS2812 status LED.
 */

#ifndef CTRL_HW_H
#define CTRL_HW_H

#include <stdbool.h>
#include <stdint.h>

/* Initialise control GPIOs and the WS2812 PIO state machine.
 * MUX_EN is driven high (mux disabled, JTAG pins hi-z) and the LED is cleared. */
void ctrl_init(void);

/* Select mux channel 0..3. Returns false if ch is out of range or the mux
 * is already enabled (reset_mux must be issued first). */
bool ctrl_set_mux(uint8_t ch);

/* Disable the mux by driving MUX_EN high. */
void ctrl_reset_mux(void);

/* Set the WS2812 LED to an RGB colour (0xRRGGBB). */
void ctrl_set_neopix(uint32_t rgb);

/* Turn the WS2812 LED off. */
void ctrl_reset_neopix(void);

#endif
