/**
 * @file lcd_core.cpp
 * @brief Core 1: display driver + LVGL + screens. See lcd_core.h.
 *
 * Memory: LVGL uses its own 64 KB pool (LV_MEM_SIZE in lv_conf.h) and two partial
 * draw buffers of 24 lines each (1/10 of the screen, SPEC.md 6.1), in RAM.
 */
#include "ui/lcd_core.h"

#include "app/app.h"
#include "lvgl.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "ui/gc9a01.h"
#include "ui/screens.h"

namespace {

// Two partial draw buffers (LVGL renders a strip, DMA sends it while the next one is drawn).
constexpr int kBufLines = 24;
alignas(4) uint16_t g_buf1[gc9a01::kWidth * kBufLines];
alignas(4) uint16_t g_buf2[gc9a01::kWidth * kBufLines];
lv_display_t* g_disp = nullptr;

uint32_t tick_ms() {
    return to_ms_since_boot(get_absolute_time());
}

// Runs in the DMA interrupt when a strip has been fully sent: tells LVGL the buffer is free again.
void flush_done() {
    lv_display_flush_ready(g_disp);
}  // called from the DMA interrupt

// LVGL hands over a rendered strip; the driver starts the DMA and returns at once.
void flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    (void)disp;
    gc9a01::flush(area->x1, area->y1, area->x2, area->y2, reinterpret_cast<const uint16_t*>(px_map), flush_done);
}

// Backlight level wanted for the power state (without a BL pin only 0 / non-0 matters: see cfg::kLcdHasBacklightPin).
uint8_t backlight_for(const UiSnapshot& snapshot) {
    switch (snapshot.power) {
        case Power::Active: return snapshot.brightness;
        case Power::Dim: return static_cast<uint8_t>(snapshot.brightness > 30 ? snapshot.brightness / 6 : 4);
        default:  // standby: with the logo the panel stays on (it cannot be switched off anyway), else blank it
            return cfg::kStandbyLogo ? static_cast<uint8_t>(snapshot.brightness > 30 ? snapshot.brightness / 6 : 4) : 0;
    }
}

}  // namespace

// Core 1 entry (after core1_entry in main.cpp made it a flash-lockout victim): init the panel and LVGL,
// then loop forever: read the snapshot published by core 0, update the UI, run LVGL timers.
// This core never touches input, USB or flash.
void lcd_core_run(App* app) {
    // (multicore_lockout_victim_init() was already called by core1_entry() in main.cpp.)
    if (!cfg::kLcdEnabled) {
        // No display: stay idle, but keep running. flash_safe_execute() refuses to write flash
        // unless the other core is a lockout victim, so this core must exist even if it does nothing.
        for (;;)
            sleep_ms(1000);
    }

    gc9a01::init();
    if (cfg::kLcdSelfTest) {  // diagnostic build: no LVGL, fixed pattern
        gc9a01::self_test();
        for (;;)
            sleep_ms(1000);
    }
    lv_init();
    lv_tick_set_cb(tick_ms);
    g_disp = lv_display_create(gc9a01::kWidth, gc9a01::kHeight);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(g_disp, g_buf1, g_buf2, sizeof(g_buf1), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(g_disp, flush_cb);

    static Ui ui;
    ui.init();

    static UiSnapshot snap;
    uint16_t          rotation  = 0xFFFF;
    uint8_t           backlight = 0xFF;
    bool              first     = true;
    for (;;) {
        app->read_snapshot(&snap);
        if (snap.rotation != rotation) {
            rotation = snap.rotation;
            gc9a01::set_rotation(rotation);
            lv_obj_invalidate(lv_screen_active());
        }
        ui.update(snap, tick_ms());
        lv_timer_handler();
        if (first) {  // switch the backlight on only after the first frame is drawn
            lv_timer_handler();
            first = false;
        }
        const uint8_t wanted_backlight = backlight_for(snap);
        if (wanted_backlight != backlight) {
            backlight = wanted_backlight;
            gc9a01::set_backlight(wanted_backlight);
        }
        sleep_ms(10);
    }
}
