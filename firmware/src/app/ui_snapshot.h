/**
 * @file ui_snapshot.h
 * @brief Everything the LCD core needs to draw one frame. Plain data.
 *
 * Core 0 (pad) owns all state and navigation logic (app/app.cpp). Core 1 (LCD)
 * only reads a consistent copy of this struct and renders it with LVGL. That keeps
 * the UI logic testable on the PC and means core 1 never touches input, USB or flash.
 *
 * WHERE TO TOUCH: to show something new on the display, add a field here, fill it
 * in app/app.cpp (App::refresh_snapshot) and draw it in ui/screens.cpp.
 */
#pragma once

#include <cstdint>

#include "storage/profile.h"
#include "storage/settings.h"

enum class Screen : uint8_t { Home, Selector, Menu, Test, Settings, Stats, Timer };
enum class Power : uint8_t { Active, Off };

enum KeyState : uint8_t { kKeyIdle, kKeyLit, kKeyArmed, kKeyCancelled };
/// Other actions of a key, shown as small marks in its cell on the map (H, 2, 3, +)
enum KeyExtra : uint8_t { kExtraHold = 1, kExtraTap2 = 2, kExtraTap3 = 4, kExtraCombo = 8 };

constexpr uint8_t kMenuItems    = 4;   ///< Test, Timer, Settings, Exit
constexpr uint8_t kSettingsRows = 10;  ///< rows of the settings screen, see App::SettingsItem
constexpr uint8_t kPeekLines    = 6;   ///< lines of the key detail: tap, hold, x2, x3, fn, combo
constexpr uint8_t kStatsPages   = 3;   ///< Time, Usage, Keys (heat map)
constexpr uint8_t kStatsRows    = 5;   ///< label/value rows of a text page

struct UiSnapshot {
    Screen   screen      = Screen::Home;
    Power    power       = Power::Active;
    bool     connected   = false;  ///< web app connected (serial port open)
    bool     remote_test = false;  ///< web app test mode: no HID is sent
    uint16_t rotation    = 0;      ///< degrees
    uint16_t message_ms  = 2000;   ///< how long the toast (key name) stays; the app uses it for the other messages too

    // Active profile
    uint8_t  profile_count                    = 0;  ///< how many profiles there are (page dots on Home)
    uint8_t  profile_index                    = 0;  ///< which one is active
    char     name[limits::kNameMax + 1]       = {};
    uint8_t  icon                             = 0;
    char     icon_id[kIconIdMax + 1]          = {};  ///< the user icon when icon == kIconCustom
    uint32_t icon_gen                         = 0;   ///< changes when a user icon is stored or removed: redraw
    uint32_t color                            = 0;
    char     enc_label[limits::kLabelMax + 1] = {};

    // Short confirmation text; shown for ~700 ms whenever toast_seq changes.
    char     toast[24] = {};
    uint32_t toast_seq = 0;

    // Selector
    uint8_t  sel_count                                          = 0;
    uint8_t  sel_index                                          = 0;
    uint8_t  sel_icons[limits::kMaxProfiles]                    = {};
    char     sel_icon_ids[limits::kMaxProfiles][kIconIdMax + 1] = {};
    uint32_t sel_colors[limits::kMaxProfiles]                   = {};
    char     sel_name[limits::kNameMax + 1]                     = {};
    bool     sel_menu_entry = false;  ///< the ring has one more position after the profiles: the menu

    // Menu and settings
    uint8_t menu_index                       = 0;
    uint8_t settings_row                     = 0;
    uint8_t settings_count                   = kSettingsRows;  ///< rows actually shown
    bool    settings_editing                 = false;
    char    settings_text[kSettingsRows][28] = {};

    // Map
    char map_labels[cfg::kKeyCount][limits::kLabelMax + 1] = {};
    bool map_peek                                          = false;  ///< Home with the knob held: the map is shown
    // Peek detail: with the knob held, the key just pressed and everything it does (0 = none, else key number)
    uint8_t peek_key                   = 0;
    char    peek_title[24]             = {};
    char    peek_lines[kPeekLines][28] = {};
    // Per-key icon (a built-in index, kIconCustom with map_icon_ids, or kIconNone) and colour (0xFF000000 | rgb, 0 = none)
    uint8_t  map_icons[cfg::kKeyCount]                    = {kIconNone, kIconNone, kIconNone, kIconNone, kIconNone,
                                                             kIconNone, kIconNone, kIconNone, kIconNone};
    char     map_icon_ids[cfg::kKeyCount][kIconIdMax + 1] = {};
    uint32_t map_colors[cfg::kKeyCount]                   = {};
    // What each key is doing, for the map used as Home: kKeyIdle, kKeyLit (pressed or just run), kKeyArmed (held, runs
    // at release), kKeyCancelled (held, the knob was turned: nothing will be sent)
    uint8_t map_state[cfg::kKeyCount]  = {};
    uint8_t map_extras[cfg::kKeyCount] = {};  ///< KeyExtra bits: the key also has hold / double / triple tap / a combo
    /// What the held key will do, or what has just run, with its gesture ("x2 F10", "hold Pause"); empty = nothing
    char map_note[40] = {};

    // Test screen: two lines, e.g. "K5 - Step Over" / "F10"
    char test_line1[40] = {};
    char test_line2[40] = {};

    // "Trigger at release" preview, drawn over Home while a key is held: 0 = none, 1 = release to fire, 2 = cancelled
    uint8_t preview           = 0;
    char    preview_line1[28] = {};
    char    preview_line2[40] = {};

    // Timer (a running timer is also drawn on Home): state 0 idle, 1 running, 2 paused, 3 finished;
    // phase 0 countdown, 1 work, 2 break, 3 long break.
    uint8_t  timer_state       = 0;
    uint8_t  timer_phase       = 0;
    uint16_t timer_fraction    = 0;   ///< 0..1000 of the current phase still to go
    char     timer_time[12]    = {};  ///< "24:59"; while idle, the length the knob has selected
    char     timer_caption[20] = {};  ///< "Pomodoro", "Work 2/4", "Break", "Time!"...

    // Timer colours chosen in the settings (0 = the default of each)
    uint32_t timer_color_work = 0;
    uint32_t timer_color_rest = 0;
    uint32_t timer_color_done = 0;

    // Screensaver (shown while power == Off): 0 = logo, 1 = icon, 2 = text, 3 = blank
    uint8_t  standby_style                     = 0;
    char     standby_text[kStandbyTextMax + 1] = {};
    uint8_t  standby_icon                      = 0;  ///< already resolved: never kIconNone
    char     standby_icon_id[kIconIdMax + 1]   = {};
    uint32_t standby_color                     = 0xFFFFFF;
    uint8_t  standby_level                     = 15;  ///< percent of standby_color

    // Statistics screen: a page of label/value rows, or (page 2) the use of each key as 0..100
    uint8_t stats_page                         = 0;
    char    stats_title[12]                    = {};
    char    stats_label[kStatsRows][14]        = {};
    char    stats_value[kStatsRows][14]        = {};
    uint8_t stats_heat[cfg::kKeyCount]         = {};
    char    stats_heat_text[cfg::kKeyCount][8] = {};
};
