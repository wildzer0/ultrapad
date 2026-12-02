/**
 * @file main.cpp
 * @brief Boot sequence and the core-0 main loop (pad side).
 *
 * Core 0: input scan -> App (gestures, actions, UI state) -> USB HID / CDC.
 * Core 1: LCD (ui/lcd_core.cpp), started first (flash writes need it as a lockout victim), idles until the App exists.
 *
 * WHERE TO TOUCH: this file only wires modules together. Behaviour belongs in
 * app/app.cpp (logic) or in the hardware modules (input/, hid/, storage/, ui/).
 */
#include "app/app.h"
#include "config.h"
#include "hardware/watchdog.h"
#include "hid/cdc_link.h"
#include "hid/usb_hid_sink.h"
#include "input/debounce.h"
#include "input/encoder_decoder.h"
#include "input/hw_input.h"
#include "pico/bootrom.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "storage/flash_fs.h"
#include "storage/icon_flash.h"
#include "storage/icon_store.h"
#include "ui/icons.h"
#include "tusb.h"
#include "output/led_blinker.h"
#include "ui/lcd_core.h"

namespace {
App* volatile g_app_for_core1 = nullptr;  // set by core 0 once the App exists; core 1 waits for it

uint32_t now_ms() {
    return to_ms_since_boot(get_absolute_time());
}

// Core 1 (LCD + LVGL) gets its own 4 KB stack: the SDK default is 2 KB, which a few UiSnapshot-sized locals overflow.
// An overflow corrupts memory and stops core 1 answering the flash lockout, so every profile save fails with
// "storage write error (code 6002)" (stage 6 = erase, 2 = PICO_ERROR_TIMEOUT).
uint32_t g_core1_stack[1024];

void core1_entry() {
    // First thing: become a lockout victim. flash_safe_execute() (every littlefs write, also the
    // format and default profiles at boot) refuses to run unless the other core is one.
    multicore_lockout_victim_init();
    while (g_app_for_core1 == nullptr)
        tight_loop_contents();  // wait until core 0 has the App
    lcd_core_run(g_app_for_core1);
}
}  // namespace

int main() {
    // 1) Escape hatch first, before anything that could hang: encoder held at power-up
    //    reboots into the UF2 bootloader (SPEC.md 6.4).
    hw_input::init();
    if (hw_input::bootloader_requested()) reset_usb_boot(0, 0);

    // 2) Core 1 first (it only idles until the App exists), then storage: the very first flash
    //    write (format / default profiles) already needs core 1 to be a lockout victim.
    multicore_launch_core1_with_stack(core1_entry, g_core1_stack, sizeof(g_core1_stack));
    while (!multicore_lockout_victim_is_initialized(1))
        tight_loop_contents();

    static FlashFs flash_fs;
    flash_fs.mount();  // formats on first boot; if unusable the app still runs with defaults in RAM-less mode
    static UsbHidSink       hid;
    static IconFlash        icon_flash;  // user icons: a flash region the LCD core reads directly
    static icons::IconStore icon_store(icon_flash);
    static App              app(flash_fs, hid, &icon_store);
    app.set_display_present(cfg::kLcdEnabled);
    app.set_encoder_button_profiles(cfg::kEncoderButtonSelectsProfile);
    app.init(now_ms());
    icons_set_store(&icon_store);
    __dmb();  // App fully built before core 1 can see the pointer
    g_app_for_core1 = &app;

    tusb_init();
    static CdcLink cdc(app);
    cdc.begin();

    gpio_init(cfg::kHeartbeatLedPin);
    gpio_set_dir(cfg::kHeartbeatLedPin, GPIO_OUT);

    // 4) Main loop.
    // One debouncer per key plus one for the encoder button; `*_prev` remember the last reported state so only changes reach App.
    Debouncer keys[cfg::kKeyCount] = {
        Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs),
        Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs),
        Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs), Debouncer(cfg::kDebounceMs)};
    bool           keys_prev[cfg::kKeyCount] = {};
    Debouncer      enc_sw(cfg::kDebounceMs);
    bool           enc_sw_prev = false;
    EncoderDecoder enc(cfg::kEncoderStepsPerDetent, false);  // direction is swapped below, from the settings
    uint32_t       next_scan  = now_ms();
    uint32_t       last_blink = next_scan;
    bool           led        = false;
    LedBlinker     profile_led(cfg::kProfileBlinkOnMs, cfg::kProfileBlinkOffMs);
    int            shown_profile = -1;  // forces a blink at power-up

    for (;;) {
        // Every iteration: USB stack, then inputs -> App, then reports out. Nothing here may block or take long: the loop runs at several kHz and the key latency depends on it.
        tud_task();
        const uint32_t now = now_ms();

        // The encoder is sampled on every iteration (fast), keys and button once per scan period.
        // Encoder lines are polled on every loop (not once per ms) so fast turns do not skip transitions.
        const uint8_t encoder_ab = hw_input::encoder_ab();
        const int8_t  step       = enc.update((encoder_ab & 2) != 0, (encoder_ab & 1) != 0);
        if (step != 0) app.on_encoder_rotate(app.encoder_invert() ? static_cast<int8_t>(-step) : step, now);

        if (static_cast<int32_t>(now - next_scan) >= 0) {
            next_scan = now + cfg::kScanPeriodMs;
            for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
                const bool pressed = keys[key_index].update(hw_input::key_pressed(key_index), now);
                if (pressed != keys_prev[key_index]) {
                    keys_prev[key_index] = pressed;
                    app.on_key(key_index, pressed, now);
                }
            }
            const bool button_pressed = enc_sw.update(hw_input::encoder_button_pressed(), now);
            if (button_pressed != enc_sw_prev) {
                enc_sw_prev = button_pressed;
                app.on_encoder_button(button_pressed, now);
            }
            app.set_usb_suspended(tud_suspended());
            app.tick(now);
        }

        // Output side: queued HID reports and the CDC (web app) line.
        hid.pump();
        cdc.task(now);

        if (cfg::kProfileBlinkEnabled) {  // N blinks = profile N (no display needed)
            // While the selector is open the LED shows the HIGHLIGHTED profile, so it works blind.
            const int target = app.selector_open() ? app.selector_index() : app.active_index();
            if (target != shown_profile) {
                shown_profile = target;
                profile_led.start(static_cast<uint8_t>(shown_profile + 1), now);
            }
            gpio_put(cfg::kHeartbeatLedPin, profile_led.update(now));
        }

        if (cfg::kHeartbeatEnabled && now - last_blink >= cfg::kHeartbeatPeriodMs) {  // heartbeat: firmware is alive
            last_blink = now;
            led        = !led;
            gpio_put(cfg::kHeartbeatLedPin, led);
        }
    }
}
