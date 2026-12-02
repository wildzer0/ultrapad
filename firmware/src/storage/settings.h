/**
 * @file settings.h
 * @brief Global settings (/settings.json): OS, layout, display, profile order.
 *
 * WHERE TO TOUCH: to add a setting
 *   1. add a field to Settings and a default,
 *   2. read/write it in settings.cpp (settings_to_json, settings_apply_json),
 *   3. show it in the Settings screen (app/ui_model.cpp) if the user should change it
 *      on the pad,
 *   4. document it in SPEC.md section 4 / 7 and bump `proto` if the web app needs it.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "actions/hid_keys.h"
#include "config.h"
#include "actions/layout.h"
#include "storage/profile.h"
#include "storage/storage.h"

constexpr size_t kStandbyTextMax  = 12;
constexpr size_t kTimerPresetsMax = 6;  // Timer::kMaxCustom

struct Settings {
    hidkeys::HostOs os             = hidkeys::HostOs::Win;
    Layout          layout         = Layout::Us;
    uint8_t         brightness     = 80;                        ///< percent, 5..100
    uint16_t        dim_s          = 30;                        ///< seconds of inactivity before dimming (0 = never)
    uint16_t        off_s          = 120;                       ///< seconds before the display turns off (0 = never)
    uint16_t        rotation       = 0;                         ///< display rotation in degrees: 0 or 180
    uint8_t         home_style     = 0;                         ///< 0 = icon + name, 1 = name only, 2 = large icon
    uint16_t        long_press_ms  = cfg::kEncoderLongPressMs;  ///< encoder held this long = menu, 300..2000
    uint16_t        key_hold_ms    = cfg::kKeyHoldMs;           ///< key held this long = hold action, 150..1500
    uint16_t        combo_ms       = cfg::kComboMs;             ///< two keys within this time = a combo, 20..200
    uint16_t        tap_ms         = cfg::kTapMs;          ///< next tap of a double/triple tap within this, 100..600
    bool            encoder_invert = cfg::kEncoderInvert;  ///< swap the rotation direction
    uint16_t        home_timeout_s = 30;  ///< seconds of inactivity before any other screen returns to Home (0 = never)
    // Screensaver (what the display shows after `off_s`; the panel has no backlight pin, so it is drawn dark)
    uint8_t  standby_style                     = 0;           ///< 0 = logo, 1 = icon, 2 = text, 3 = blank
    char     standby_text[kStandbyTextMax + 1] = "ULTRAPAD";  ///< shown by the logo and text styles
    uint8_t  standby_icon = kIconNone;  ///< built-in index, kIconCustom or kIconNone (= the profile's icon)
    char     standby_icon_id[kIconIdMax + 1] = {};
    uint32_t standby_color                   = 0xFFFFFF;  ///< 0xRRGGBB, drawn at `standby_level` percent
    uint8_t  standby_level                   = 15;        ///< 5..60
    // Timer colours (0 = default: the profile colour for work, green for rests, red for "Time!")
    uint32_t timer_work = 0;
    uint32_t timer_rest = 0x2EB67D;
    uint32_t timer_done = 0xE5484D;
    // The user's own countdowns for the Timer page (seconds), up to kTimerPresetsMax
    uint32_t timer_presets[kTimerPresetsMax] = {};
    uint8_t  ntimer_presets                  = 0;
    bool release_trigger = false;  ///< keys fire when released (a preview shows while held; turning the knob cancels)
    char active[limits::kIdMax + 1]                      = {};
    char order[limits::kMaxProfiles][limits::kIdMax + 1] = {};
    uint8_t norder                                       = 0;
    bool    dirty                                        = false;  ///< set when something changed and must be saved
};

/** Serialise to JSON. @return length written, or -1 if cap is too small. */
int settings_to_json(const Settings& settings, char* out, size_t cap);

/**
 * Apply the fields present in `json` (partial updates allowed). Unknown fields are
 * ignored. With `include_order` the "active" and "order" fields are applied too
 * (used when loading from flash, not for web app updates).
 * @return false on invalid JSON or an out-of-range value; `s` is unchanged then.
 */
bool settings_apply_json(Settings* settings, const char* json, size_t len, bool include_order, char* err,
                         size_t err_cap);

/** Load /settings.json (defaults if missing or broken). */
void settings_load(Storage& storage, Settings* settings);
/** Save /settings.json and clear `dirty`. @return false if the write failed. */
bool settings_save(Storage& storage, Settings* settings);

constexpr const char* kSettingsPath = "/settings.json";
