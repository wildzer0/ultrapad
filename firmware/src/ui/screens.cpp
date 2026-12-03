/**
 * @file screens.cpp
 * @brief See screens.h. All drawing code of the firmware lives here.
 *
 * The display is round (240x240): text must stay inside the inscribed square
 * (about 170x170 px, SPEC.md section 4); rings and arcs use the border.
 */
#include "ui/screens.h"

#include <cstdio>
#include <cstring>

#include "lvgl.h"
#include "macropad_ui.h"
#include "screens/screen_home_gen.h"
#include "screens/screen_home_icon_gen.h"
#include "screens/screen_map_fn_gen.h"
#include "screens/screen_map_gen.h"
#include "screens/screen_menu_gen.h"
#include "screens/screen_home_name_gen.h"
#include "screens/screen_release_cancelled_gen.h"
#include "screens/screen_release_preview_gen.h"
#include "screens/screen_selector_gen.h"
#include "screens/screen_settings_gen.h"
#include "screens/screen_standby_gen.h"
#include "screens/screen_standby_icon_gen.h"
#include "screens/screen_standby_text_gen.h"
#include "screens/screen_stats_gen.h"
#include "screens/screen_stats_keys_gen.h"
#include "screens/screen_test_gen.h"
#include "screens/screen_test_idle_gen.h"
#include "screens/screen_timer_gen.h"
#include "ui/icon_bitmaps.h"
#include "ui/icons.h"

namespace {

// ---- Look and feel: change these to restyle the whole UI -------------------------------
constexpr uint32_t kColorBg   = 0x000000;
constexpr uint32_t kColorText = 0xFFFFFF;
constexpr uint32_t kColorDim  = 0x7A7A7A;
constexpr uint32_t kColorCell = 0x1C1C1C;
constexpr uint32_t kColorOk   = 0x2EB67D;
constexpr uint32_t kColorWarn = 0xF2A93B;
constexpr uint32_t kColorBad  = 0xE5484D;
// Standby logo: kept very dark on purpose (the backlight cannot be switched off, so a bright picture would glow).
constexpr uint32_t kToastMs   = 700;
constexpr int      kRingWidth = 7;

const lv_font_t* font_tiny() {
    return &lv_font_montserrat_10;
}
const lv_font_t* font_mini() {
    return &lv_font_montserrat_12;
}
const lv_font_t* font_small() {
    return &lv_font_montserrat_14;
}
const lv_font_t* font_medium() {
    return &lv_font_montserrat_20;
}
const lv_font_t* font_large() {
    return &lv_font_montserrat_28;
}
const lv_font_t* font_icon() {
    return &lv_font_montserrat_40;
}
// -----------------------------------------------------------------------------------------

// Short helpers (C, make_label, make_box, make_ring) keep the screen builders below readable.
lv_color_t C(uint32_t rgb) {
    return lv_color_hex(rgb);
}

lv_obj_t* make_label(lv_obj_t* parent, const char* text, const lv_font_t* font, uint32_t color, int x, int y,
                     int width = 0) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, C(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    if (width > 0) {
        lv_obj_set_width(label, width);
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    }
    lv_obj_align(label, LV_ALIGN_CENTER, x, y);
    return label;
}

// Width in pixels of the longest word of `text` (words are separated by spaces).
int32_t widest_word(const char* text, const lv_font_t* font) {
    int32_t widest = 0;
    char    word[40];
    size_t  length = 0;
    for (const char* cursor = text;; ++cursor) {
        if (*cursor == ' ' || *cursor == '\0') {
            if (length > 0) {
                word[length] = '\0';
                lv_point_t size;
                lv_text_get_size(&size, word, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
                if (size.x > widest) widest = size.x;
            }
            length = 0;
            if (*cursor == '\0') break;
        } else if (length + 1 < sizeof(word)) {
            word[length++] = *cursor;
        }
    }
    return widest;
}

// Show `text` in the existing `label`, whose width and height (as designed in the editor) are the box to fit it in:
// in the biggest of `fonts` (biggest first) that fits: (a bigger font on two lines beats a smaller one on one line);
// never splitting a word; if nothing fits, the smallest font cut with "...".
// This is what keeps long labels, names and descriptions inside the round screen.
void fit_label(lv_obj_t* label, const char* text, const lv_font_t* const* fonts, int font_count,
               bool allow_wrap = true) {
    lv_obj_update_layout(label);
    const int box_width  = lv_obj_get_width(label);
    const int box_height = lv_obj_get_height(label);

    const lv_font_t* chosen = nullptr;
    bool             wrap   = false;
    for (int font_index = 0; font_index < font_count && !chosen; ++font_index) {
        lv_point_t size;
        lv_text_get_size(&size, text, fonts[font_index], 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (size.x <= box_width) {
            chosen = fonts[font_index];  // fits on one line
            break;
        }
        if (!allow_wrap) continue;
        lv_text_get_size(&size, text, fonts[font_index], 0, 0, box_width, LV_TEXT_FLAG_NONE);
        if (size.y <= box_height && widest_word(text, fonts[font_index]) <= box_width) {
            chosen = fonts[font_index];  // fits on several lines
            wrap   = true;
        }
    }
    const bool truncated_text = chosen == nullptr;
    if (truncated_text) chosen = fonts[font_count - 1];

    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, chosen, 0);
    if (truncated_text) {
        const int line_height = lv_font_get_line_height(chosen);
        int       lines       = allow_wrap ? box_height / line_height : 1;
        if (widest_word(text, chosen) > box_width) lines = 1;  // a word that cannot fit: cut it, never split it
        if (lines < 1) lines = 1;
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(label, lines * line_height);
    } else {
        lv_label_set_long_mode(label, wrap ? LV_LABEL_LONG_MODE_WRAP : LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_height(label, LV_SIZE_CONTENT);  // the box height was only the limit: keep the text centred
    }
}

// A label created by the code: same fitting, box given in pixels, centred at (x, y).
lv_obj_t* make_fit_label(lv_obj_t* parent, const char* text, const lv_font_t* const* fonts, int font_count,
                         uint32_t color, int x, int y, int box_width, int box_height, bool allow_wrap = true) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_style_text_color(label, C(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_size(label, box_width, box_height);
    lv_obj_align(label, LV_ALIGN_CENTER, x, y);
    fit_label(label, text, fonts, font_count, allow_wrap);
    return label;
}

template <size_t N>
lv_obj_t* make_fit_label(lv_obj_t* parent, const char* text, const lv_font_t* const (&fonts)[N], uint32_t color, int x,
                         int y, int box_width, int box_height, bool allow_wrap = true) {
    return make_fit_label(parent, text, fonts, static_cast<int>(N), color, x, y, box_width, box_height, allow_wrap);
}

// A profile icon about `size_px` tall: a bitmap (recoloured) when the icon has one, otherwise a font glyph.
// Glyph sizes are the three fonts we have (20, 28, 40 px); anything bigger scales the 40 px glyph.
// A user icon (`icon == kIconCustom`, named by `custom_id`) is drawn from the flash scaled to `size_px`; a missing one
// falls back to the keyboard glyph. Masks take `color`, full-colour icons are drawn as they are.
lv_obj_t* make_icon(lv_obj_t* parent, uint8_t icon, const char* custom_id, uint32_t color, int size_px, int x, int y) {
    if (icon == kIconCustom) {
        bool                  is_color = false;
        const lv_image_dsc_t* image    = custom_icon_image(custom_id, &is_color);
        if (image) {
            const int larger  = image->header.w > image->header.h ? image->header.w : image->header.h;
            lv_obj_t* picture = lv_image_create(parent);
            lv_image_set_src(picture, image);
            lv_image_set_scale(picture, static_cast<uint32_t>(256 * size_px / larger));
            if (!is_color) {
                lv_obj_set_style_image_recolor(picture, C(color), 0);
                lv_obj_set_style_image_recolor_opa(picture, LV_OPA_COVER, 0);
            }
            lv_obj_align(picture, LV_ALIGN_CENTER, x, y);
            return picture;
        }
        icon = 0;
    }
    const lv_image_dsc_t* image = icon_image(icon);
    if (image) {
        lv_obj_t* picture = lv_image_create(parent);
        lv_image_set_src(picture, image);
        lv_image_set_scale(picture, static_cast<uint32_t>(256 * size_px / kIconBitmapSize));
        lv_obj_set_style_image_recolor(picture, C(color), 0);
        lv_obj_set_style_image_recolor_opa(picture, LV_OPA_COVER, 0);
        lv_obj_align(picture, LV_ALIGN_CENTER, x, y);
        return picture;
    }
    const lv_font_t* font  = size_px >= 36 ? font_icon() : size_px >= 24 ? font_large() : font_medium();
    lv_obj_t*        glyph = make_label(parent, icon_glyph(icon), font, color, x, y);
    if (size_px > 40) lv_obj_set_style_transform_scale(glyph, static_cast<int32_t>(256 * size_px / 40), 0);
    return glyph;
}

lv_obj_t* make_box(lv_obj_t* parent, int width, int height, uint32_t background, int radius, int x, int y) {
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, width, height);
    lv_obj_set_style_bg_color(box, C(background), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, radius, 0);
    lv_obj_set_scrollable(box, false);
    lv_obj_align(box, LV_ALIGN_CENTER, x, y);
    return box;
}

void make_ring(lv_obj_t* parent, uint32_t color, int width = kRingWidth) {
    lv_obj_t* ring = lv_obj_create(parent);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, 240, 240);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ring, width, 0);
    lv_obj_set_style_border_color(ring, C(color), 0);
    lv_obj_set_style_border_opa(ring, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(ring, false);
    lv_obj_align(ring, LV_ALIGN_CENTER, 0, 0);
}

void status_dots(lv_obj_t* parent, const UiSnapshot& snapshot) {
    if (snapshot.connected) make_box(parent, 8, 8, kColorOk, LV_RADIUS_CIRCLE, 0, -104);
    if (snapshot.remote_test) make_label(parent, "TEST", font_small(), kColorWarn, 0, -88);
}

// Colour of the timer ring and time (set in the settings): work in the profile colour, rests green, finished red.
uint32_t timer_color(const UiSnapshot& snapshot) {
    if (snapshot.timer_state == 3) return snapshot.timer_color_done ? snapshot.timer_color_done : kColorBad;
    if (snapshot.timer_phase == 2 || snapshot.timer_phase == 3)
        return snapshot.timer_color_rest ? snapshot.timer_color_rest : kColorOk;
    return snapshot.timer_color_work ? snapshot.timer_color_work : snapshot.color;
}

// An arc along the edge of the display that is used up CLOCKWISE from 12 o'clock, like the hand of a clock:
// `fraction` (0..1000) is how much of the circle is still left. What is left stays anchored at 12 and its other
// end moves clockwise as time passes (full ring at the start, nothing at the end).
void make_timer_arc(lv_obj_t* parent, uint32_t color, uint16_t fraction, int width) {
    if (fraction == 0) return;  // nothing left to draw (and a zero-length arc would be drawn as a full one)
    if (fraction > 1000) fraction = 1000;
    lv_obj_t* arc = lv_arc_create(parent);
    lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
    lv_obj_set_clickable(arc, false);
    lv_obj_set_size(arc, 240, 240);
    lv_arc_set_rotation(arc, 270);  // 0 degrees = 12 o'clock
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_angles(arc, static_cast<int32_t>((1000 - fraction) * 360 / 1000), 360);
    lv_obj_set_style_arc_width(arc, width, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, C(color), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, false, LV_PART_INDICATOR);
    lv_obj_align(arc, LV_ALIGN_CENTER, 0, 0);
}

// ---- Screens ---------------------------------------------------------------------------------

// Each build_* function draws one screen from the snapshot. To ADD a screen: a Screen enum value
// (ui_snapshot.h), a build_ function here, a case in Ui::render(), and App::go()/dispatch for it.

// "Trigger at release": while a key is held the display says what it will do (or that it was cancelled).
void build_preview(lv_obj_t* root, const UiSnapshot& snapshot) {
    const bool     cancelled = snapshot.preview == 2;
    const uint32_t accent    = cancelled ? kColorBad : snapshot.color;
    make_ring(root, accent);
    make_label(root, cancelled ? "NOT SENT" : "RELEASE TO SEND", font_mini(), kColorDim, 0, -70);
    const lv_font_t* const title_fonts[] = {font_large(), font_medium(), font_small()};
    make_fit_label(root, snapshot.preview_line1, title_fonts, kColorText, 0, -34, 170, 40);
    if (!cancelled) {
        const lv_font_t* const action_fonts[] = {font_large(), font_medium(), font_small(), font_mini()};
        make_fit_label(root, snapshot.preview_line2, action_fonts, accent, 0, 22, 170, 64);
        make_label(root, "turn the knob to cancel", font_mini(), kColorDim, 0, 78, 150);
    } else {
        make_label(root, "release the key", font_small(), kColorDim, 0, 22, 150);
    }
}

void build_home(lv_obj_t* root, const UiSnapshot& snapshot, bool toast) {
    if (snapshot.preview) {
        build_preview(root, snapshot);
        return;
    }
    make_ring(root, snapshot.timer_state != 0 ? kColorCell : snapshot.color);  // the timer arc draws over it
    status_dots(root, snapshot);
    const bool show_icon = snapshot.home_style != 1;
    const bool show_name = snapshot.home_style != 2;
    if (show_icon) {
        make_icon(root, snapshot.icon, snapshot.icon_id, snapshot.color, snapshot.home_style == 2 ? 62 : 40, 0,
                  snapshot.home_style == 2 ? 0 : -28);
    }
    if (show_name) {
        const lv_font_t* const name_fonts[] = {font_large(), font_medium(), font_small(), font_mini()};
        make_fit_label(root, snapshot.name, name_fonts, kColorText, 0, show_icon ? 24 : 0, 170, show_icon ? 50 : 90);
    }
    if (snapshot.timer_state != 0) {  // a running (or paused, or finished) timer: ring over the border + time below
        const uint32_t color = timer_color(snapshot);
        make_timer_arc(root, color, snapshot.timer_state == 3 ? 1000 : snapshot.timer_fraction, kRingWidth);
        make_label(root, snapshot.timer_time, font_medium(), snapshot.timer_state == 2 ? kColorDim : color, 0, 90);
    }
    if (snapshot.enc_label[0] && snapshot.home_style == 0)
        make_label(root, snapshot.enc_label, font_small(), kColorDim, 0, 62, 150);
    if (toast && snapshot.toast[0]) {
        lv_obj_t*              box           = make_box(root, 144, 32, snapshot.color, 16, 0, 76);
        const lv_font_t* const toast_fonts[] = {font_medium(), font_small(), font_mini()};
        make_fit_label(box, snapshot.toast, toast_fonts, kColorBg, 0, 0, 132, 28, false);
    }
}

void build_selector(lv_obj_t* root, const UiSnapshot& snapshot) {
    make_ring(root, snapshot.color);
    constexpr int kRadius = 90;
    for (uint8_t profile_index = 0; profile_index < snapshot.sel_count; ++profile_index) {
        const int32_t angle = -90 + profile_index * 360 / snapshot.sel_count;  // starts at the top, clockwise
        const int     x     = static_cast<int>((lv_trigo_cos(static_cast<int16_t>(angle)) * kRadius) >> 15);
        const int     y     = static_cast<int>((lv_trigo_sin(static_cast<int16_t>(angle)) * kRadius) >> 15);
        const bool    sel   = profile_index == snapshot.sel_index;
        make_icon(root, snapshot.sel_icons[profile_index], snapshot.sel_icon_ids[profile_index],
                  sel ? kColorText : snapshot.sel_colors[profile_index], sel ? 28 : 20, x, y);
    }
    make_icon(root, snapshot.sel_icons[snapshot.sel_index], snapshot.sel_icon_ids[snapshot.sel_index],
              snapshot.sel_colors[snapshot.sel_index], 40, 0, -14);
    const lv_font_t* const name_fonts[] = {font_medium(), font_small(), font_mini()};
    make_fit_label(root, snapshot.sel_name, name_fonts, kColorText, 0, 34, 130, 40);
    if (snapshot.sel_menu) make_label(root, "click: select   hold: back", font_tiny(), kColorDim, 0, 13, 150);
}

void build_menu(lv_obj_t* root, const UiSnapshot& snapshot) {
    make_ring(root, snapshot.color);
    static const char* const kItems[kMenuItems] = {"Profiles", "Map", "Test", "Timer", "Settings", "Exit"};
    for (uint8_t item_index = 0; item_index < kMenuItems; ++item_index) {
        const bool sel = item_index == snapshot.menu_index;
        char       text[24];
        std::snprintf(text, sizeof(text), "%s%s", sel ? "> " : "", kItems[item_index]);
        make_label(root, text, font_medium(), sel ? snapshot.color : kColorDim, 0, -80 + item_index * 32, 170);
    }
}

void build_settings(lv_obj_t* root, const UiSnapshot& snapshot) {
    make_ring(root, snapshot.color);
    // Window of five rows centred on the selected one.
    int first = static_cast<int>(snapshot.settings_row) - 2;
    if (first > snapshot.settings_count - 5) first = snapshot.settings_count - 5;
    if (first < 0) first = 0;
    for (int window_row = 0; window_row < 5 && first + window_row < snapshot.settings_count; ++window_row) {
        const int  row = first + window_row;
        const bool sel = row == snapshot.settings_row;
        char       text[44];
        if (sel && snapshot.settings_editing)
            std::snprintf(text, sizeof(text), "< %s >", snapshot.settings_text[row]);
        else
            std::snprintf(text, sizeof(text), "%s%s", sel ? "> " : "", snapshot.settings_text[row]);
        const lv_font_t* const row_fonts[] = {font_medium(), font_small(), font_mini()};
        make_fit_label(root, text, row_fonts,
                       sel ? (snapshot.settings_editing ? kColorWarn : snapshot.color) : kColorDim, 0,
                       -64 + window_row * 32, 170, 24, false);
    }
}

// Map: the 3x3 pad as it is on the desk. Each cell has the key number (small, top-left) and its label, which shrinks
// or wraps onto two lines to fit. A long press of the knob shows the Fn layer (orange) for as long as it is held.
void build_map(lv_obj_t* root, const UiSnapshot& snapshot) {
    const bool     fn_layer = snapshot.map_fn_layer;
    const uint32_t accent   = fn_layer ? kColorWarn : snapshot.color;
    make_ring(root, accent, 3);  // thin: the cells reach the edge of the circle
    constexpr int kCellWidth = 60, kCellHeight = 46, kGap = 3;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            const int key_index = row * 3 + column;
            const int x         = (column - 1) * (kCellWidth + kGap);
            const int y         = (row - 1) * (kCellHeight + kGap);
            // A key with its own colour tints its cell (the Fn layer keeps its orange).
            const bool has_color  = !fn_layer && snapshot.map_colors[key_index] != 0;
            uint32_t   cell_color = fn_layer ? kColorWarn : kColorCell;
            if (has_color) {
                const lv_color_t tint = lv_color_mix(C(snapshot.map_colors[key_index] & 0xFFFFFF), C(kColorCell), 120);
                cell_color            = lv_color_to_u32(tint) & 0xFFFFFF;
            }
            lv_obj_t*   cell     = make_box(root, kCellWidth, kCellHeight, cell_color, 9, x, y);
            const char* label    = fn_layer ? snapshot.map_fn_labels[key_index] : snapshot.map_labels[key_index];
            const bool  empty    = label[0] == '\0' || std::strcmp(label, "-") == 0;
            const bool  has_icon = !fn_layer && snapshot.map_icons[key_index] != kIconNone;
            char        number[4];
            std::snprintf(number, sizeof(number), "%d", key_index + 1);
            make_label(cell, number, font_tiny(), fn_layer ? 0x6B4A10 : has_color ? 0xC8C8C8 : 0x5A5A5A, -21, -14);
            const uint32_t text_color = fn_layer ? kColorBg : (empty ? kColorDim : kColorText);
            if (has_icon) {  // icon above, a one-line label below
                make_icon(cell, snapshot.map_icons[key_index], snapshot.map_icon_ids[key_index],
                          has_color ? kColorText : snapshot.color, 22, 0, -5);
                const lv_font_t* const small_fonts[] = {font_mini(), font_tiny()};
                if (!empty) make_fit_label(cell, label, small_fonts, text_color, 0, 15, kCellWidth - 2, 14, false);
            } else {
                const lv_font_t* const label_fonts[] = {font_small(), font_mini(), font_tiny()};
                make_fit_label(cell, empty ? "-" : label, label_fonts, text_color, 0, 5, kCellWidth - 2, 32);
            }
        }
    }
    if (fn_layer) {
        lv_obj_t* badge = make_box(root, 40, 18, kColorWarn, 9, 0, -90);
        make_label(badge, "FN", font_small(), kColorBg, 0, 0);
        make_label(root, "release to go back", font_tiny(), kColorDim, 0, 99);
    } else {
        make_label(root, "MAP", font_mini(), kColorDim, 0, -90);
        make_label(root, "hold: Fn   click: back", font_tiny(), kColorDim, 0, 99);
    }
    if (snapshot.enc_label[0]) {
        char text[24];
        std::snprintf(text, sizeof(text), "knob: %s", snapshot.enc_label);
        make_label(root, text, font_mini(), kColorDim, 0, 85, 150);
    }
}

// Test: what a key or the knob WOULD do. Long descriptions shrink and wrap instead of running off the screen.
void build_test(lv_obj_t* root, const UiSnapshot& snapshot) {
    make_ring(root, kColorWarn);
    if (!snapshot.test_line1[0]) {
        make_label(root, "Test", font_large(), kColorWarn, 0, -20);
        make_label(root, "Press a key or turn", font_small(), kColorDim, 0, 24, 160);
        make_label(root, "Hold knob: exit", font_small(), kColorDim, 0, 44, 160);
        return;
    }
    const lv_font_t* const title_fonts[]  = {font_medium(), font_small(), font_mini()};
    const lv_font_t* const action_fonts[] = {font_large(), font_medium(), font_small(), font_mini()};
    make_fit_label(root, snapshot.test_line1, title_fonts, kColorText, 0, -40, 184, 44);
    make_fit_label(root, snapshot.test_line2, action_fonts, kColorWarn, 0, 22, 184, 70);
    make_label(root, "hold knob: exit", font_tiny(), kColorDim, 0, 94, 150);
}

// One "label ........ value" row of the statistics page.
void stats_row(lv_obj_t* root, const char* label, const char* value, int y, uint32_t color) {
    lv_obj_t* row  = make_box(root, 156, 24, kColorBg, 0, 0, y);
    lv_obj_t* name = lv_label_create(row);
    lv_label_set_text(name, label);
    lv_obj_set_style_text_font(name, font_small(), 0);
    lv_obj_set_style_text_color(name, C(kColorDim), 0);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t* number = lv_label_create(row);
    lv_label_set_text(number, value);
    lv_obj_set_style_text_font(number, font_small(), 0);
    lv_obj_set_style_text_color(number, C(color), 0);
    lv_obj_align(number, LV_ALIGN_RIGHT_MID, 0, 0);
}

// Timer: big clock inside a ring that empties. Idle shows the preset the knob has picked.
void build_timer(lv_obj_t* root, const UiSnapshot& snapshot) {
    const uint32_t color = timer_color(snapshot);
    make_ring(root, kColorCell);
    if (snapshot.timer_state != 0)
        make_timer_arc(root, color, snapshot.timer_state == 3 ? 1000 : snapshot.timer_fraction, kRingWidth);
    make_label(root, snapshot.timer_caption, font_medium(), color, 0, -64, 150);
    make_label(root, snapshot.timer_time, font_icon(), snapshot.timer_state == 2 ? kColorDim : kColorText, 0, -8, 190);
    const char* hint  = snapshot.timer_state == 0   ? "click to start"
                        : snapshot.timer_state == 1 ? "click: pause   turn: home"
                        : snapshot.timer_state == 2 ? "click: resume   turn: cancel"
                                                    : "press any key";
    const char* hint2 = snapshot.timer_state == 0   ? "turn: choose   hold: menu"
                        : snapshot.timer_state == 3 ? ""
                                                    : "hold: cancel";
    make_label(root, hint, font_mini(), kColorDim, 0, 54, 170);
    if (hint2[0]) make_label(root, hint2, font_mini(), kColorDim, 0, 74, 170);
}

// Statistics: pages Time and Usage are label/value rows; the last page is a heat map of the 9 keys.
void build_stats(lv_obj_t* root, const UiSnapshot& snapshot) {
    make_ring(root, snapshot.color, 3);
    make_label(root, snapshot.stats_title, font_medium(), snapshot.color, 0, -86);
    if (snapshot.stats_page + 1 < kStatsPages) {
        for (uint8_t row = 0; row < kStatsRows; ++row) {
            if (!snapshot.stats_label[row][0]) continue;
            stats_row(root, snapshot.stats_label[row], snapshot.stats_value[row], -48 + row * 28, kColorText);
        }
    } else {
        constexpr int kCellWidth = 52, kCellHeight = 36, kGap = 4;
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 3; ++column) {
                const int key_index = row * 3 + column;
                // The busier the key, the closer its cell is to the profile colour.
                const lv_color_t shade = lv_color_mix(C(snapshot.color), C(kColorCell),
                                                      static_cast<uint8_t>(snapshot.stats_heat[key_index] * 255 / 100));
                lv_obj_t* cell = make_box(root, kCellWidth, kCellHeight, 0, 8, (column - 1) * (kCellWidth + kGap),
                                          (row - 1) * (kCellHeight + kGap) - 2);
                lv_obj_set_style_bg_color(cell, shade, 0);
                make_label(cell, snapshot.stats_heat_text[key_index], font_small(),
                           snapshot.stats_heat[key_index] > 55 ? kColorBg : kColorText, 0, 0);
            }
        }
    }
    for (uint8_t page = 0; page < kStatsPages; ++page)  // page dots
        make_box(root, 7, 7, page == snapshot.stats_page ? snapshot.color : kColorCell, LV_RADIUS_CIRCLE,
                 (page - 1) * 14, 96);
}

// Standby (the screensaver): the panel cannot be switched off (no backlight pin), so it shows something quiet and
// dark, chosen in the settings: the pad's logo (the 3x3 keys with the knob in the middle, and a text), an icon, a text,
// or nothing. The colour is drawn at `standby_level` percent so it never glares.
uint32_t dimmed(uint32_t rgb, int percent) {
    return lv_color_to_u32(lv_color_mix(C(rgb), C(kColorBg), static_cast<uint8_t>(percent * 255 / 100))) & 0xFFFFFF;
}

void build_standby(lv_obj_t* root, const UiSnapshot& snapshot) {
    const uint32_t low  = dimmed(snapshot.standby_color, snapshot.standby_level);
    const uint32_t high = dimmed(snapshot.standby_color, snapshot.standby_level * 8 / 5);  // the knob, a bit brighter
    switch (snapshot.standby_style) {
        case 3: return;  // blank
        case 1:
            make_ring(root, low, 2);
            make_icon(root, snapshot.standby_icon, snapshot.standby_icon_id, low, 62, 0, 0);
            return;
        case 2: {
            make_ring(root, low, 2);
            const lv_font_t* const fonts[] = {font_icon(), font_large(), font_medium(), font_small()};
            make_fit_label(root, snapshot.standby_text, fonts, low, 0, 0, 170, 90);
            return;
        }
        default: break;
    }
    make_ring(root, low, 2);
    constexpr int kKey = 20, kPitch = 28;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            const bool knob = row == 1 && column == 1;
            make_box(root, kKey, kKey, knob ? high : low, knob ? LV_RADIUS_CIRCLE : 5, (column - 1) * kPitch,
                     (row - 1) * kPitch - 10);
        }
    }
    if (snapshot.standby_text[0]) make_label(root, snapshot.standby_text, font_small(), low, 0, 62);
}

// ---- Screens designed in the LVGL Pro Editor (../ui) -------------------------------------------------------
// The editor writes screen_*_create() (static look: layout, colours, fonts). The firmware only fills the widgets that
// have a `name` in the XML. The names are a contract: tools/check_ui_names.py checks that they exist (ui/README.md).

// A named widget of `screen`, or nullptr if the designer removed or renamed it (the code then just skips it).
lv_obj_t* named(lv_obj_t* screen, const char* name) {
    return lv_obj_find_by_name(screen, name);
}

void fit_named(lv_obj_t* screen, const char* name, const char* text, const lv_font_t* const* fonts, int font_count,
               bool allow_wrap = true) {
    if (lv_obj_t* label = named(screen, name)) fit_label(label, text, fonts, font_count, allow_wrap);
}

void set_bg(lv_obj_t* screen, const char* name, uint32_t rgb) {
    if (lv_obj_t* widget = named(screen, name)) lv_obj_set_style_bg_color(widget, C(rgb), 0);
}

void set_border(lv_obj_t* screen, const char* name, uint32_t rgb) {
    if (lv_obj_t* widget = named(screen, name)) lv_obj_set_style_border_color(widget, C(rgb), 0);
}

void set_hidden(lv_obj_t* screen, const char* name, bool hidden) {
    if (lv_obj_t* widget = named(screen, name)) lv_obj_set_hidden(widget, hidden);
}

void set_text_color(lv_obj_t* screen, const char* name, uint32_t rgb) {
    if (lv_obj_t* widget = named(screen, name)) lv_obj_set_style_text_color(widget, C(rgb), 0);
}

// "name_N" of the printf-style `format` (e.g. "map_key_%d"), looked up in `screen`.
lv_obj_t* named_indexed(lv_obj_t* screen, const char* format, int index) {
    char name[24];
    std::snprintf(name, sizeof(name), format, index);
    return named(screen, name);
}

// Draw the icon in `slot` (an empty widget the designer placed) at the size of the box, centred.
void fill_slot(lv_obj_t* slot, uint8_t icon, const char* custom_id, uint32_t color) {
    lv_obj_update_layout(slot);  // the size set in the XML is only known after a layout pass
    make_icon(slot, icon, custom_id, color, lv_obj_get_width(slot), 0, 0);
}

void set_text(lv_obj_t* screen, const char* name, const char* text) {
    if (lv_obj_t* label = named(screen, name)) lv_label_set_text(label, text);
}

// The timer arc (component timer_arc): used up clockwise from 12 o'clock, what is left stays anchored there.
// Hidden when no timer runs or nothing is left (a zero-length arc would be drawn as a full one).
void set_timer_arc(lv_obj_t* screen, const UiSnapshot& snapshot) {
    lv_obj_t* arc = named(screen, "timer_arc_indicator");
    if (!arc) return;
    uint16_t fraction = snapshot.timer_state == 3 ? 1000 : snapshot.timer_fraction;
    if (fraction > 1000) fraction = 1000;
    lv_obj_set_hidden(arc, snapshot.timer_state == 0 || fraction == 0);
    lv_arc_set_angles(arc, static_cast<int32_t>((1000 - fraction) * 360 / 1000), 360);
    lv_obj_set_style_arc_color(arc, C(timer_color(snapshot)), LV_PART_INDICATOR);
}

// "Trigger at release": while a key is held the display says what it will do (or that it was cancelled).
lv_obj_t* create_preview_screen(const UiSnapshot& snapshot) {
    const bool             cancelled     = snapshot.preview == 2;
    const lv_font_t* const title_fonts[] = {font_28, font_20, font_14};
    lv_obj_t*              screen = cancelled ? screen_release_cancelled_create() : screen_release_preview_create();
    fit_named(screen, "preview_title", snapshot.preview_line1, title_fonts, 3);
    if (!cancelled) {
        const lv_font_t* const action_fonts[] = {font_28, font_20, font_14, font_12};
        set_border(screen, "preview_ring", snapshot.color);
        set_text_color(screen, "preview_action", snapshot.color);
        fit_named(screen, "preview_action", snapshot.preview_line2, action_fonts, 4);
    }
    return screen;
}

// Home: the profile (ring, icon, name, knob label) and, over it, what is going on: connection, test mode, timer, toast.
lv_obj_t* create_home_screen(const UiSnapshot& snapshot, bool toast) {
    if (snapshot.preview) return create_preview_screen(snapshot);
    lv_obj_t*  screen = snapshot.home_style == 1   ? screen_home_name_create()
                        : snapshot.home_style == 2 ? screen_home_icon_create()
                                                   : screen_home_create();
    const bool timer  = snapshot.timer_state != 0;
    set_border(screen, "home_ring", timer ? kColorCell : snapshot.color);  // the timer arc draws over it
    set_hidden(screen, "home_dot", !snapshot.connected);
    set_hidden(screen, "home_test", !snapshot.remote_test);

    // Timer: the arc is used up clockwise from 12 o'clock (what is left stays anchored there), time below.
    set_timer_arc(screen, snapshot);
    const uint32_t timer_rgb = timer_color(snapshot);
    set_hidden(screen, "home_timer_time", !timer);
    if (lv_obj_t* time = named(screen, "home_timer_time")) {
        lv_label_set_text(time, snapshot.timer_time);
        lv_obj_set_style_text_color(time, C(snapshot.timer_state == 2 ? kColorDim : timer_rgb), 0);
    }

    const lv_font_t* const name_fonts[] = {font_28, font_20, font_14, font_12};
    fit_named(screen, "home_name", snapshot.name, name_fonts, 4);
    if (lv_obj_t* slot = named(screen, "icon_slot")) fill_slot(slot, snapshot.icon, snapshot.icon_id, snapshot.color);
    if (lv_obj_t* label = named(screen, "home_enc_label")) {
        lv_label_set_text(label, snapshot.enc_label);
        lv_obj_set_hidden(label, snapshot.enc_label[0] == '\0');
    }

    const bool show_toast = toast && snapshot.toast[0];
    set_hidden(screen, "home_toast", !show_toast);
    if (show_toast) {
        set_bg(screen, "home_toast", snapshot.color);
        const lv_font_t* const toast_fonts[] = {font_20, font_14, font_12};
        fit_named(screen, "home_toast_text", snapshot.toast, toast_fonts, 3, false);
    }
    return screen;
}

lv_obj_t* create_selector_screen(const UiSnapshot& snapshot) {
    lv_obj_t* screen = screen_selector_create();
    set_border(screen, "selector_ring", snapshot.color);
    if (lv_obj_t* orbit = named(screen, "selector_orbit")) {  // the profiles on a circle, starting at the top
        lv_obj_update_layout(orbit);
        const int radius = lv_obj_get_width(orbit) / 2 - 30;
        for (uint8_t profile_index = 0; profile_index < snapshot.sel_count; ++profile_index) {
            const int32_t angle = -90 + profile_index * 360 / snapshot.sel_count;
            const int     x     = static_cast<int>((lv_trigo_cos(static_cast<int16_t>(angle)) * radius) >> 15);
            const int     y     = static_cast<int>((lv_trigo_sin(static_cast<int16_t>(angle)) * radius) >> 15);
            const bool    sel   = profile_index == snapshot.sel_index;
            make_icon(orbit, snapshot.sel_icons[profile_index], snapshot.sel_icon_ids[profile_index],
                      sel ? kColorText : snapshot.sel_colors[profile_index], sel ? 28 : 20, x, y);
        }
    }
    if (lv_obj_t* slot = named(screen, "icon_slot")) {
        fill_slot(slot, snapshot.sel_icons[snapshot.sel_index], snapshot.sel_icon_ids[snapshot.sel_index],
                  snapshot.sel_colors[snapshot.sel_index]);
    }
    const lv_font_t* const name_fonts[] = {font_20, font_14, font_12};
    fit_named(screen, "selector_name", snapshot.sel_name, name_fonts, 3);
    set_hidden(screen, "selector_hint", !snapshot.sel_menu);
    return screen;
}

// The entries and their texts are in the XML (menu_item_0 ..): the code adds "> " and the colour to the selected one.
lv_obj_t* create_menu_screen(const UiSnapshot& snapshot) {
    lv_obj_t* screen = screen_menu_create();
    set_border(screen, "menu_ring", snapshot.color);
    for (uint8_t item_index = 0; item_index < kMenuItems; ++item_index) {
        lv_obj_t* label = named_indexed(screen, "menu_item_%d", item_index);
        if (!label) continue;
        const bool sel = item_index == snapshot.menu_index;
        char       text[40];
        std::snprintf(text, sizeof(text), "%s%s", sel ? "> " : "", lv_label_get_text(label));
        lv_label_set_text(label, text);
        lv_obj_set_style_text_color(label, C(sel ? snapshot.color : kColorDim), 0);
    }
    return screen;
}

lv_obj_t* create_settings_screen(const UiSnapshot& snapshot) {
    constexpr int kRows  = 5;
    lv_obj_t*     screen = screen_settings_create();
    set_border(screen, "settings_ring", snapshot.color);
    int first = static_cast<int>(snapshot.settings_row) - 2;  // window of five rows centred on the selected one
    if (first > snapshot.settings_count - kRows) first = snapshot.settings_count - kRows;
    if (first < 0) first = 0;
    for (int window_row = 0; window_row < kRows; ++window_row) {
        lv_obj_t* label = named_indexed(screen, "settings_row_%d", window_row);
        if (!label) continue;
        const int row = first + window_row;
        if (row >= snapshot.settings_count) {
            lv_obj_set_hidden(label, true);
            continue;
        }
        const bool sel = row == snapshot.settings_row;
        char       text[44];
        if (sel && snapshot.settings_editing)
            std::snprintf(text, sizeof(text), "< %s >", snapshot.settings_text[row]);
        else
            std::snprintf(text, sizeof(text), "%s%s", sel ? "> " : "", snapshot.settings_text[row]);
        const lv_font_t* const row_fonts[] = {font_20, font_14, font_12};
        fit_label(label, text, row_fonts, 3, false);
        lv_obj_set_style_text_color(label,
                                    C(sel ? (snapshot.settings_editing ? kColorWarn : snapshot.color) : kColorDim), 0);
    }
    return screen;
}

// Map: each key_cell is filled by name (see components/key_cell.xml). The Fn layer (knob held) is orange.
lv_obj_t* create_map_screen(const UiSnapshot& snapshot) {
    const bool fn_layer = snapshot.map_fn_layer;
    lv_obj_t*  screen   = fn_layer ? screen_map_fn_create() : screen_map_create();
    if (!fn_layer) set_border(screen, "map_ring", snapshot.color);
    for (int key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
        lv_obj_t* cell = named_indexed(screen, "map_key_%d", key_index);
        if (!cell) continue;
        // A key with its own colour tints its cell (the Fn layer keeps its orange).
        const bool has_color  = !fn_layer && snapshot.map_colors[key_index] != 0;
        uint32_t   cell_color = fn_layer ? kColorWarn : kColorCell;
        if (has_color) {
            const lv_color_t tint = lv_color_mix(C(snapshot.map_colors[key_index] & 0xFFFFFF), C(kColorCell), 120);
            cell_color            = lv_color_to_u32(tint) & 0xFFFFFF;
        }
        lv_obj_set_style_bg_color(cell, C(cell_color), 0);
        set_text_color(cell, "cell_number", fn_layer ? 0x6B4A10 : has_color ? 0xC8C8C8 : 0x5A5A5A);

        const char*    label    = fn_layer ? snapshot.map_fn_labels[key_index] : snapshot.map_labels[key_index];
        const bool     empty    = label[0] == '\0' || std::strcmp(label, "-") == 0;
        const bool     has_icon = !fn_layer && snapshot.map_icons[key_index] != kIconNone;
        const uint32_t text_rgb = fn_layer ? kColorBg : (empty ? kColorDim : kColorText);
        set_hidden(cell, "cell_label", has_icon);
        set_hidden(cell, "cell_icon_slot", !has_icon);
        set_hidden(cell, "cell_label_small", !has_icon || empty);
        if (has_icon) {  // icon above, a one-line label below
            if (lv_obj_t* slot = named(cell, "cell_icon_slot")) {
                fill_slot(slot, snapshot.map_icons[key_index], snapshot.map_icon_ids[key_index],
                          has_color ? kColorText : snapshot.color);
            }
            const lv_font_t* const small_fonts[] = {font_12, font_10};
            set_text_color(cell, "cell_label_small", text_rgb);
            if (!empty) fit_named(cell, "cell_label_small", label, small_fonts, 2, false);
        } else {
            const lv_font_t* const label_fonts[] = {font_14, font_12, font_10};
            set_text_color(cell, "cell_label", text_rgb);
            fit_named(cell, "cell_label", empty ? "-" : label, label_fonts, 3);
        }
    }
    if (lv_obj_t* label = named(screen, "map_knob_label")) {
        char text[24];
        std::snprintf(text, sizeof(text), "knob: %s", snapshot.enc_label);
        lv_label_set_text(label, text);
        lv_obj_set_hidden(label, snapshot.enc_label[0] == '\0');
    }
    return screen;
}

// Statistics: pages Time and Usage are label/value rows; the last page is a heat map of the 9 keys.
lv_obj_t* create_stats_screen(const UiSnapshot& snapshot) {
    const bool keys_page = snapshot.stats_page + 1 >= kStatsPages;
    lv_obj_t*  screen    = keys_page ? screen_stats_keys_create() : screen_stats_create();
    set_border(screen, "stats_ring", snapshot.color);
    set_text(screen, "stats_title", snapshot.stats_title);
    set_text_color(screen, "stats_title", snapshot.color);
    if (!keys_page) {
        for (uint8_t row = 0; row < kStatsRows; ++row) {
            lv_obj_t* line = named_indexed(screen, "stats_row_%d", row);
            if (!line) continue;
            lv_obj_set_hidden(line, !snapshot.stats_label[row][0]);
            set_text(line, "row_label", snapshot.stats_label[row]);
            set_text(line, "row_value", snapshot.stats_value[row]);
        }
    } else {
        for (int key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
            lv_obj_t* cell = named_indexed(screen, "heat_cell_%d", key_index);
            if (!cell) continue;
            // The busier the key, the closer its cell is to the profile colour.
            const lv_color_t shade = lv_color_mix(C(snapshot.color), C(kColorCell),
                                                  static_cast<uint8_t>(snapshot.stats_heat[key_index] * 255 / 100));
            lv_obj_set_style_bg_color(cell, shade, 0);
            set_text(cell, "heat_label", snapshot.stats_heat_text[key_index]);
            set_text_color(cell, "heat_label", snapshot.stats_heat[key_index] > 55 ? kColorBg : kColorText);
        }
    }
    for (uint8_t page = 0; page < kStatsPages; ++page) {  // page dots
        if (lv_obj_t* dot = named_indexed(screen, "stats_dot_%d", page)) {
            lv_obj_set_style_bg_color(dot, C(page == snapshot.stats_page ? snapshot.color : kColorCell), 0);
        }
    }
    return screen;
}

// Timer: big clock inside a ring that empties. Idle shows the preset the knob has picked.
lv_obj_t* create_timer_screen(const UiSnapshot& snapshot) {
    lv_obj_t*      screen = screen_timer_create();
    const uint32_t color  = timer_color(snapshot);
    set_timer_arc(screen, snapshot);
    set_text(screen, "timer_caption", snapshot.timer_caption);
    set_text_color(screen, "timer_caption", color);
    set_text(screen, "timer_time", snapshot.timer_time);
    set_text_color(screen, "timer_time", snapshot.timer_state == 2 ? kColorDim : kColorText);
    const char* hint1 = snapshot.timer_state == 0   ? "click to start"
                        : snapshot.timer_state == 1 ? "click: pause   turn: home"
                        : snapshot.timer_state == 2 ? "click: resume   turn: cancel"
                                                    : "press any key";
    const char* hint2 = snapshot.timer_state == 0   ? "turn: choose   hold: menu"
                        : snapshot.timer_state == 3 ? ""
                                                    : "hold: cancel";
    set_text(screen, "timer_hint1", hint1);
    set_text(screen, "timer_hint2", hint2);
    set_hidden(screen, "timer_hint2", hint2[0] == '\0');
    return screen;
}

lv_obj_t* create_test_screen(const UiSnapshot& snapshot) {
    if (!snapshot.test_line1[0]) return screen_test_idle_create();
    lv_obj_t*              screen         = screen_test_create();
    const lv_font_t* const title_fonts[]  = {font_20, font_14, font_12};
    const lv_font_t* const action_fonts[] = {font_28, font_20, font_14, font_12};
    fit_named(screen, "test_line1", snapshot.test_line1, title_fonts, 3);
    fit_named(screen, "test_line2", snapshot.test_line2, action_fonts, 4);
    return screen;
}

// Standby: colours are the standby colour at the chosen level, so the logo never glares.
// Returns nullptr for the "blank" style (the empty base screen is used).
lv_obj_t* create_standby_screen(const UiSnapshot& snapshot) {
    const uint32_t low  = dimmed(snapshot.standby_color, snapshot.standby_level);
    const uint32_t high = dimmed(snapshot.standby_color, snapshot.standby_level * 8 / 5);  // the knob, a bit brighter
    switch (snapshot.standby_style) {
        case 3: return nullptr;
        case 1: {
            lv_obj_t* screen = screen_standby_icon_create();
            set_border(screen, "standby_ring", low);
            if (lv_obj_t* slot = named(screen, "icon_slot"))
                fill_slot(slot, snapshot.standby_icon, snapshot.standby_icon_id, low);
            return screen;
        }
        case 2: {
            lv_obj_t* screen = screen_standby_text_create();
            set_border(screen, "standby_ring", low);
            if (lv_obj_t* label = named(screen, "standby_text")) {
                lv_obj_set_style_text_color(label, C(low), 0);
                const lv_font_t* const fonts[] = {font_40, font_28, font_20, font_14};
                fit_label(label, snapshot.standby_text, fonts, 4);
            }
            return screen;
        }
        default: break;
    }
    lv_obj_t* screen = screen_standby_create();
    set_border(screen, "standby_ring", low);
    for (int key_index = 0; key_index < 9; ++key_index) {
        char name[16];
        std::snprintf(name, sizeof(name), "standby_key_%d", key_index);
        set_bg(screen, name, key_index == 4 ? high : low);
    }
    if (lv_obj_t* label = named(screen, "standby_text")) {
        lv_obj_set_style_text_color(label, C(low), 0);
        lv_label_set_text(label, snapshot.standby_text);
        lv_obj_set_hidden(label, snapshot.standby_text[0] == '\0');
    }
    return screen;
}

// The designed screen for `snapshot`, or nullptr when it is drawn by the old code below (not migrated yet, blank).
lv_obj_t* create_designed_screen(const UiSnapshot& snapshot, bool toast) {
    if (!cfg::kDesignedUi) return nullptr;
    if (cfg::kStandbyLogo && snapshot.power == Power::Off) return create_standby_screen(snapshot);
    switch (snapshot.screen) {
        case Screen::Home: return create_home_screen(snapshot, toast);
        case Screen::Selector: return create_selector_screen(snapshot);
        case Screen::Menu: return create_menu_screen(snapshot);
        case Screen::Settings: return create_settings_screen(snapshot);
        case Screen::Map: return create_map_screen(snapshot);
        case Screen::Test: return create_test_screen(snapshot);
        case Screen::Stats: return create_stats_screen(snapshot);
        case Screen::Timer: return create_timer_screen(snapshot);
        default: return nullptr;
    }
}

}  // namespace

void Ui::init() {
    macropad_ui_init("");  // fonts and styles of the UI designed in ui/ (LVGL Pro)
    root_ = lv_screen_active();
    lv_obj_set_style_bg_color(root_, C(kColorBg), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(root_, false);
}

// The UI is rebuilt from scratch on every change (cheap at this size); nothing keeps state between frames.
// A migrated screen is created by the code the LVGL Pro Editor generated and replaces the base screen while shown.
void Ui::render(const UiSnapshot& snapshot) {
    if (designed_) {  // back to the base screen first, so the old one can go before the next is made
        lv_screen_load(root_);
        lv_obj_delete(designed_);
        designed_ = nullptr;
    }
    icons_begin_frame();
    if (lv_obj_t* designed = create_designed_screen(snapshot, toast_visible_)) {
        lv_screen_load(designed);
        designed_ = designed;
        return;
    }
    lv_obj_clean(root_);
    if (cfg::kStandbyLogo && snapshot.power == Power::Off) {
        build_standby(root_, snapshot);
        return;
    }
    switch (snapshot.screen) {
        case Screen::Home: build_home(root_, snapshot, toast_visible_); break;
        case Screen::Selector: build_selector(root_, snapshot); break;
        case Screen::Menu: build_menu(root_, snapshot); break;
        case Screen::Settings: build_settings(root_, snapshot); break;
        case Screen::Map: build_map(root_, snapshot); break;
        case Screen::Test: build_test(root_, snapshot); break;
        case Screen::Stats: build_stats(root_, snapshot); break;
        case Screen::Timer: build_timer(root_, snapshot); break;
    }
}

// Decide whether anything visible changed; only then re-render, so an idle pad uses no CPU for drawing.
void Ui::update(const UiSnapshot& snapshot, uint32_t now_ms) {
    // A new toast starts its 700 ms timer; it is only drawn on the Home screen.
    if (snapshot.toast_seq != last_toast_seq_) {
        last_toast_seq_ = snapshot.toast_seq;
        toast_until_    = now_ms + kToastMs;
        toast_visible_  = true;
    }
    bool toast_changed = false;
    if (toast_visible_ && static_cast<int32_t>(now_ms - toast_until_) >= 0) {
        toast_visible_ = false;
        toast_changed  = true;
    }

    // Redraw only when something visible changed. Dim and brightness do not alter the picture; standby does
    // (the logo), but only when the logo is in use.
    // The copy lives in the object, NOT on the stack: a UiSnapshot is over 1 KB and core 1 has a small stack
    // (two local copies once overflowed it and froze the flash lockout, see main.cpp).
    candidate_       = snapshot;
    candidate_.power = (cfg::kStandbyLogo && snapshot.power == Power::Off) ? Power::Off : Power::Active;
    if (have_shown_ && !toast_changed && std::memcmp(&candidate_, &shown_, sizeof(candidate_)) == 0) return;

    shown_      = candidate_;
    have_shown_ = true;
    render(candidate_);
}
