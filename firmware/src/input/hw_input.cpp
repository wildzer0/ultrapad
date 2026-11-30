/**
 * @file hw_input.cpp
 * @brief GPIO reads for keys and encoder. See hw_input.h.
 */
#include "input/hw_input.h"

#include "config.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"

namespace hw_input {

// All inputs are switches to GND with the internal pull-up, so no external resistors are needed.
static void setup_input(uint8_t pin) {
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);  // switches connect the pin to GND, so idle level is high
}

void init() {
    for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index)
        setup_input(cfg::kKeyPins[key_index]);
    setup_input(cfg::kEncoderPinA);
    setup_input(cfg::kEncoderPinB);
    setup_input(cfg::kEncoderPinSw);
}

// Raw (not debounced) level, inverted: low = pressed. Debounce happens in main.cpp.
bool key_pressed(uint8_t index) {
    if (index >= cfg::kKeyCount) return false;
    return !gpio_get(cfg::kKeyPins[index]);  // active low
}

bool encoder_button_pressed() {
    return !gpio_get(cfg::kEncoderPinSw);
}

// The two encoder lines as a 2-bit value (A is bit 1, B is bit 0) for EncoderDecoder.
uint8_t encoder_ab() {
    return static_cast<uint8_t>((gpio_get(cfg::kEncoderPinA) ? 2 : 0) | (gpio_get(cfg::kEncoderPinB) ? 1 : 0));
}

// Checked first thing in main(): encoder button held while plugging in = reboot to the UF2 bootloader (works even if the rest of the firmware is broken).
bool bootloader_requested() {
    sleep_ms(cfg::kBootSettleMs);  // let the pull-up settle before sampling
    return encoder_button_pressed();
}

}  // namespace hw_input
