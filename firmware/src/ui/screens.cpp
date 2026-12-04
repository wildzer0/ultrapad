/**
 * @file screens.cpp
 * @brief See screens.h. All drawing code of the firmware lives here.
 *
 * The display is round (240x240): text must stay inside the inscribed square
 * (about 170x170 px, SPEC.md section 4); rings and arcs use the border.
 */
#include "ui/screens.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "lvgl.h"
#include "macropad_ui.h"
#include "screens/screen_home_gen.h"
#include "screens/screen_home_map_gen.h"
#include "screens/screen_map_fn_gen.h"
#include "screens/screen_map_gen.h"
#include "screens/screen_menu_gen.h"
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

// ---- Colours used by the code (the look of the screens is in the LVGL Pro project, ../ui) ----------------
constexpr uint32_t kColorBg   = 0x000000;
constexpr uint32_t kColorText = 0xFFFFFF;
constexpr uint32_t kColorDim  = 0x7A7A7A;
constexpr uint32_t kColorCell = 0x1C1C1C;
constexpr uint32_t kColorOk   = 0x2EB67D;
constexpr uint32_t kColorWarn = 0xF2A93B;
constexpr uint32_t kColorBad  = 0xE5484D;
constexpr uint32_t kToastMs   = 1000;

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

// Short helpers: C() makes a colour, make_label() a plain label (used for the glyph icons).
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

// Colour of the timer ring and time (set in the settings): work in the profile colour, rests green, finished red.
uint32_t timer_color(const UiSnapshot& snapshot) {
    if (snapshot.timer_state == 3) return snapshot.timer_color_done ? snapshot.timer_color_done : kColorBad;
    if (snapshot.timer_phase == 2 || snapshot.timer_phase == 3)
        return snapshot.timer_color_rest ? snapshot.timer_color_rest : kColorOk;
    return snapshot.timer_color_work ? snapshot.timer_color_work : snapshot.color;
}

// Standby (the screensaver): the panel cannot be switched off (no backlight pin), so it shows something quiet and
// dark, chosen in the settings: the pad's logo (the 3x3 keys with the knob in the middle, and a text), an icon, a text,
// or nothing. The colour is drawn at `standby_level` percent so it never glares.
uint32_t dimmed(uint32_t rgb, int percent) {
    return lv_color_to_u32(lv_color_mix(C(rgb), C(kColorBg), static_cast<uint8_t>(percent * 255 / 100))) & 0xFFFFFF;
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

// The nine key_cells of a map (screen_map, screen_map_fn and the Home style "map"), filled by name (see
// components/key_cell.xml). Fn layer = orange. On the Home style "map" a key that is held lights up (profile colour),
// an armed one (trigger at release) gets a border, a cancelled one turns red.
void fill_map_cells(lv_obj_t* screen, const UiSnapshot& snapshot) {
    const bool fn_layer = snapshot.map_fn_layer;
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
        const uint8_t state = snapshot.map_state[key_index];
        const bool    lit   = state == kKeyLit || state == kKeyCancelled;
        if (state == kKeyLit) cell_color = fn_layer ? kColorText : snapshot.color;
        if (state == kKeyCancelled) cell_color = kColorBad;
        if (state == kKeyArmed) {
            cell_color = lv_color_to_u32(lv_color_mix(C(snapshot.color), C(cell_color), 90)) & 0xFFFFFF;
            lv_obj_set_style_border_width(cell, 2, 0);
            lv_obj_set_style_border_color(cell, C(snapshot.color), 0);
        }
        lv_obj_set_style_bg_color(cell, C(cell_color), 0);
        const uint32_t mark_rgb = lit ? 0x303030 : fn_layer ? 0x6B4A10 : has_color ? 0xC8C8C8 : 0x5A5A5A;
        set_text_color(cell, "cell_number", mark_rgb);
        // Small marks for the key's other actions: H hold, 2 double tap, 3 triple tap, + combo (not on the Fn layer)
        char          marks[6]     = {};
        const uint8_t extras       = snapshot.map_extras[key_index];
        size_t        marks_length = 0;
        if (!fn_layer) {
            if (extras & kExtraHold) marks[marks_length++] = 'H';
            if (extras & kExtraTap2) marks[marks_length++] = '2';
            if (extras & kExtraTap3) marks[marks_length++] = '3';
            if (extras & kExtraCombo) marks[marks_length++] = '+';
        }
        set_text(cell, "cell_extras", marks);
        set_text_color(cell, "cell_extras", mark_rgb);
        set_hidden(cell, "cell_extras", marks_length == 0);

        const char*    label    = fn_layer ? snapshot.map_fn_labels[key_index] : snapshot.map_labels[key_index];
        const bool     empty    = label[0] == '\0' || std::strcmp(label, "-") == 0;
        const bool     has_icon = !fn_layer && snapshot.map_icons[key_index] != kIconNone;
        const uint32_t text_rgb = fn_layer || lit ? kColorBg : (empty ? kColorDim : kColorText);
        set_hidden(cell, "cell_label", has_icon);
        set_hidden(cell, "cell_icon_slot", !has_icon);
        set_hidden(cell, "cell_label_small", !has_icon || empty);
        if (has_icon) {  // icon above, a one-line label below
            if (lv_obj_t* slot = named(cell, "cell_icon_slot")) {
                fill_slot(slot, snapshot.map_icons[key_index], snapshot.map_icon_ids[key_index],
                          lit         ? kColorBg
                          : has_color ? kColorText
                                      : snapshot.color);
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
}

// "knob: Volume" under the map, or what a held key will do (trigger at release: just the action, in the profile colour;
// the border of the key already says it is armed) / "not sent". One line in the biggest font that fits, else cut with
// "...".
void fill_map_knob_label(lv_obj_t* screen, const UiSnapshot& snapshot, bool allow_preview) {
    lv_obj_t* label = named(screen, "map_knob_label");
    if (!label) return;
    char     text[48] = {};
    uint32_t color    = kColorDim;
    if (allow_preview && snapshot.preview == 2) {
        std::snprintf(text, sizeof(text), "not sent");
        color = kColorBad;
    } else if (allow_preview && snapshot.map_note[0]) {  // "x2 F10": the gesture and what it runs
        std::snprintf(text, sizeof(text), "%s", snapshot.map_note);
        color = snapshot.color;
    } else if (allow_preview && snapshot.preview == 1) {
        std::snprintf(text, sizeof(text), "%s", snapshot.preview_line2);
        color = snapshot.color;
    } else if (allow_preview && snapshot.map_peek && snapshot.map_fn_layer) {
        std::snprintf(text, sizeof(text), "Fn layer");
        color = kColorWarn;
    } else if (allow_preview && snapshot.map_peek) {
        std::snprintf(text, sizeof(text), "+ key = Fn");
    } else if (snapshot.enc_label[0]) {
        std::snprintf(text, sizeof(text), "knob: %s", snapshot.enc_label);
    }
    const lv_font_t* const fonts[] = {font_12, font_10};
    fit_label(label, text, fonts, 2, false);
    lv_obj_set_style_text_color(label, C(color), 0);
    lv_obj_set_hidden(label, text[0] == '\0');
}

// One dot per profile in the `home_dots` box: the active one bigger and in the profile colour. Tells at a glance
// which profile is active and how many there are, even when two profiles share a colour.
void fill_profile_dots(lv_obj_t* screen, const UiSnapshot& snapshot) {
    lv_obj_t* box = named(screen, "home_dots");
    if (!box || snapshot.profile_count < 2) return;  // a single profile needs no pager
    lv_obj_update_layout(box);
    const int count   = snapshot.profile_count;
    const int spacing = count > 1 ? std::min<int>(14, (lv_obj_get_width(box) - 12) / (count - 1)) : 0;
    for (int dot_index = 0; dot_index < count; ++dot_index) {
        const bool active = dot_index == snapshot.profile_index;
        const int  size   = active ? 10 : 6;
        lv_obj_t*  dot    = lv_obj_create(box);
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, size, size);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(dot, C(active ? snapshot.color : 0x4A4A4A), 0);
        lv_obj_align(dot, LV_ALIGN_CENTER, (dot_index * 2 - (count - 1)) * spacing / 2, 0);
    }
}

// Home: the profile (ring, icon, name, knob label, page dots) and, over it, what is going on: connection, test mode,
// timer, toast. While the knob is held the map of the keys (the peek) takes its place.
lv_obj_t* create_home_screen(const UiSnapshot& snapshot, bool toast) {
    const bool map_style = snapshot.map_peek;  // the peek (see App::map_home())
    // A held key (trigger at release) covers the screen with what it will do.
    if (snapshot.preview && !map_style) return create_preview_screen(snapshot);
    lv_obj_t*      screen = map_style ? screen_home_map_create() : screen_home_create();
    const bool     timer  = snapshot.timer_state != 0;
    const uint32_t ring_rgb =
        map_style && snapshot.map_fn_layer ? kColorWarn : snapshot.color;  // timer arc goes over it
    set_border(screen, "home_ring", ring_rgb);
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
    const bool show_toast = toast && snapshot.toast[0];
    if (lv_obj_t* label = named(screen, "home_enc_label")) {
        lv_label_set_text(label, snapshot.enc_label);
        lv_obj_set_hidden(label, snapshot.enc_label[0] == '\0' || show_toast);  // the toast takes its place
    }
    fill_profile_dots(screen, snapshot);

    if (map_style) {
        const lv_font_t* const title_fonts[] = {font_14, font_12};
        fit_named(screen, "peek_title", snapshot.name, title_fonts, 2, false);
        fill_map_cells(screen, snapshot);
        fill_map_knob_label(screen, snapshot, true);
        if (timer) set_hidden(screen, "map_knob_label", true);  // the time takes its place
    }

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
        const int     radius         = lv_obj_get_width(orbit) / 2 - 30;
        const uint8_t position_count = static_cast<uint8_t>(snapshot.sel_count + (snapshot.sel_menu_entry ? 1 : 0));
        for (uint8_t position = 0; position < position_count; ++position) {
            const int32_t angle     = -90 + position * 360 / position_count;
            const int     x         = static_cast<int>((lv_trigo_cos(static_cast<int16_t>(angle)) * radius) >> 15);
            const int     y         = static_cast<int>((lv_trigo_sin(static_cast<int16_t>(angle)) * radius) >> 15);
            const bool    sel       = position == snapshot.sel_index;
            const bool    menu_slot = position == snapshot.sel_count;  // only when sel_menu_entry: the last position
            if (menu_slot) {
                make_icon(orbit, kIconSettings, "", sel ? kColorText : kColorDim, sel ? 28 : 20, x, y);
            } else {
                make_icon(orbit, snapshot.sel_icons[position], snapshot.sel_icon_ids[position],
                          sel ? kColorText : snapshot.sel_colors[position], sel ? 28 : 20, x, y);
            }
        }
    }
    if (lv_obj_t* slot = named(screen, "icon_slot")) {
        if (snapshot.sel_menu_entry && snapshot.sel_index == snapshot.sel_count)
            fill_slot(slot, kIconSettings, "", kColorText);
        else
            fill_slot(slot, snapshot.sel_icons[snapshot.sel_index], snapshot.sel_icon_ids[snapshot.sel_index],
                      snapshot.sel_colors[snapshot.sel_index]);
    }
    const lv_font_t* const name_fonts[] = {font_20, font_14, font_12};
    fit_named(screen, "selector_name", snapshot.sel_name, name_fonts, 3);
    set_hidden(screen, "selector_hint", true);  // the selector is only opened with the knob held now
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

// Map: the 3x3 pad as on the desk (menu Map = a cheat sheet). The Fn layer (knob held) is orange.
lv_obj_t* create_map_screen(const UiSnapshot& snapshot) {
    lv_obj_t* screen = snapshot.map_fn_layer ? screen_map_fn_create() : screen_map_create();
    if (!snapshot.map_fn_layer) set_border(screen, "map_ring", snapshot.color);
    fill_map_cells(screen, snapshot);
    fill_map_knob_label(screen, snapshot, false);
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

// The screen for `snapshot`, made by the code the LVGL Pro Editor generated; nullptr = blank (standby "blank" style).
// To ADD a screen: an entry in the Screen enum (ui_snapshot.h), a create_*_screen() above and a case here; the
// compiler warns about a Screen value without a case.
lv_obj_t* create_designed_screen(const UiSnapshot& snapshot, bool toast) {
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
    }
    return nullptr;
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
// The screen is created by the code generated from the LVGL Pro project (../ui) and replaces the base screen while
// shown; the base screen stays empty and black (the "blank" standby).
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
