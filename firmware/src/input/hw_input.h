/**
 * @file hw_input.h
 * @brief Raw GPIO access for keys and encoder (Pico SDK). Core 0 only.
 *
 * WHERE TO TOUCH: pin numbers live in config.h, not here. This module only
 * turns "which GPIO" into "is it pressed?". All levels are returned already
 * inverted for the active-low wiring (true = pressed / contact closed), except
 * encoder_ab() which returns the raw line levels the decoder expects.
 */
#pragma once

#include <cstdint>

namespace hw_input {

/** Configure all key and encoder GPIOs as inputs with pull-ups. Call once at boot. */
void init();

/** @return true when key `index` (0..8 = K1..K9) is physically pressed (no debounce). */
bool key_pressed(uint8_t index);

/** @return true when the encoder push button is pressed (no debounce). */
bool encoder_button_pressed();

/** @return raw levels of encoder lines A and B, bit1 = A, bit0 = B (true = high). */
uint8_t encoder_ab();

/**
 * Boot-time check: is the encoder button held right now?
 * Used to force the USB bootloader even if the rest of the firmware is broken.
 * Must be called right after init() and before anything else is started.
 */
bool bootloader_requested();

}  // namespace hw_input
