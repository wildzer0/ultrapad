/**
 * @file main.cpp
 * @brief Phase 0 bring-up firmware: logs keys and encoder over USB serial.
 *
 * What it does:
 *  - heartbeat: the on-board LED blinks (proves the firmware is running);
 *  - prints "K<n> down/up" for the 9 keys (debounced);
 *  - prints "ENC cw/ccw" for each encoder detent and "ENC SW down/up" for the button;
 *  - holding the encoder button while plugging in USB reboots into the UF2
 *    bootloader (no BOOTSEL button needed);
 *  - opening the serial port at 1200 baud also reboots into the bootloader
 *    (provided by pico_stdio_usb).
 *
 * WHERE TO TOUCH: later phases replace this loop with the two-core design
 * (core 0 = pad, core 1 = LCD), see SPEC.md 6.3.
 */
#include <cstdio>

#include "config.h"
#include "input/debounce.h"
#include "input/encoder_decoder.h"
#include "input/hw_input.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"

int main() {
  // 1) Boot-time escape hatch: must come before anything that could hang.
  hw_input::init();
  if (hw_input::bootloader_requested()) {
    reset_usb_boot(0, 0);  // never returns
  }

  stdio_init_all();  // USB CDC; does not wait for a host to connect

  gpio_init(cfg::kHeartbeatLedPin);
  gpio_set_dir(cfg::kHeartbeatLedPin, GPIO_OUT);

  Debouncer keys[cfg::kKeyCount] = {
      Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs),
      Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs),
      Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs)};
  bool keys_prev[cfg::kKeyCount] = {};
  Debouncer enc_sw(cfg::kDebounceMs);
  bool enc_sw_prev = false;
  EncoderDecoder enc(cfg::kEncoderStepsPerDetent, cfg::kEncoderInvert);

  uint32_t next_scan_ms = to_ms_since_boot(get_absolute_time());
  uint32_t last_blink_ms = next_scan_ms;
  bool led = false;

  while (true) {
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    if (static_cast<int32_t>(now - next_scan_ms) < 0) continue;
    next_scan_ms = now + cfg::kScanPeriodMs;

    for (uint8_t i = 0; i < cfg::kKeyCount; ++i) {
      const bool s = keys[i].update(hw_input::key_pressed(i), now);
      if (s != keys_prev[i]) {
        keys_prev[i] = s;
        std::printf("K%u %s\n", static_cast<unsigned>(i + 1), s ? "down" : "up");
      }
    }

    const bool sw = enc_sw.update(hw_input::encoder_button_pressed(), now);
    if (sw != enc_sw_prev) {
      enc_sw_prev = sw;
      std::printf("ENC SW %s\n", sw ? "down" : "up");
    }

    const uint8_t ab = hw_input::encoder_ab();
    const int8_t step = enc.update((ab & 2) != 0, (ab & 1) != 0);
    if (step != 0) std::printf("ENC %s\n", step > 0 ? "cw" : "ccw");

    if (now - last_blink_ms >= cfg::kHeartbeatPeriodMs) {
      last_blink_ms = now;
      led = !led;
      gpio_put(cfg::kHeartbeatLedPin, led);
    }
  }
}
