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
constexpr uint32_t kToastMs   = 700;
constexpr int      kRingWidth = 7;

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

// A profile icon about `size_px` tall: a bitmap (recoloured) when the icon has one, otherwise a font glyph.
// Glyph sizes are the three fonts we have (20, 28, 40 px); anything bigger scales the 40 px glyph.
lv_obj_t* make_icon(lv_obj_t* parent, uint8_t icon, uint32_t color, int size_px, int x, int y) {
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
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(box, LV_ALIGN_CENTER, x, y);
    return box;
}

void make_ring(lv_obj_t* parent, uint32_t color) {
    lv_obj_t* ring = lv_obj_create(parent);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, 240, 240);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ring, kRingWidth, 0);
    lv_obj_set_style_border_color(ring, C(color), 0);
    lv_obj_set_style_border_opa(ring, LV_OPA_COVER, 0);
    lv_obj_remove_flag(ring, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(ring, LV_ALIGN_CENTER, 0, 0);
}

/** Copy at most `n` bytes without cutting a UTF-8 character in half. */
void truncated(char* dst, size_t cap, const char* src, size_t length) {
    size_t len = std::strlen(src);
    if (len > length) {
        len = length;
        while (len > 0 && (static_cast<unsigned char>(src[len]) & 0xC0) == 0x80)
            --len;
    }
    if (len >= cap) len = cap - 1;
    std::memcpy(dst, src, len);
    dst[len] = '\0';
}

void status_dots(lv_obj_t* parent, const UiSnapshot& snapshot) {
    if (snapshot.connected) make_box(parent, 8, 8, kColorOk, LV_RADIUS_CIRCLE, 0, -104);
    if (snapshot.remote_test) make_label(parent, "TEST", font_small(), kColorWarn, 0, -88);
}

// ---- Screens ---------------------------------------------------------------------------------

// Each build_* function draws one screen from the snapshot. To ADD a screen: a Screen enum value
// (ui_snapshot.h), a build_ function here, a case in Ui::render(), and App::go()/dispatch for it.
void build_home(lv_obj_t* root, const UiSnapshot& snapshot, bool toast) {
    make_ring(root, snapshot.color);
    status_dots(root, snapshot);
    const bool show_icon = snapshot.home_style != 1;
    const bool show_name = snapshot.home_style != 2;
    if (show_icon) {
        make_icon(root, snapshot.icon, snapshot.color, snapshot.home_style == 2 ? 62 : 40, 0,
                  snapshot.home_style == 2 ? 0 : -28);
    }
    if (show_name) {
        const bool long_name = std::strlen(snapshot.name) > 10;
        make_label(root, snapshot.name, long_name ? font_medium() : font_large(), kColorText, 0, show_icon ? 24 : 0,
                   170);
    }
    if (snapshot.enc_label[0] && snapshot.home_style == 0)
        make_label(root, snapshot.enc_label, font_small(), kColorDim, 0, 62);
    if (toast && snapshot.toast[0]) {
        lv_obj_t* box = make_box(root, 170, 34, snapshot.color, 17, 0, 82);
        make_label(box, snapshot.toast, font_medium(), kColorBg, 0, 0, 160);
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
        make_icon(root, snapshot.sel_icons[profile_index], sel ? kColorText : snapshot.sel_colors[profile_index],
                  sel ? 28 : 20, x, y);
    }
    make_icon(root, snapshot.sel_icons[snapshot.sel_index], snapshot.sel_colors[snapshot.sel_index], 40, 0, -14);
    make_label(root, snapshot.sel_name, font_medium(), kColorText, 0, 34, 150);
}

void build_menu(lv_obj_t* root, const UiSnapshot& snapshot) {
    make_ring(root, snapshot.color);
    static const char* const kItems[kMenuItems] = {"Map", "Test", "Settings", "Exit"};
    for (uint8_t item_index = 0; item_index < kMenuItems; ++item_index) {
        const bool sel = item_index == snapshot.menu_index;
        char       text[24];
        std::snprintf(text, sizeof(text), "%s%s", sel ? "> " : "", kItems[item_index]);
        make_label(root, text, font_large(), sel ? snapshot.color : kColorDim, 0, -60 + item_index * 40, 170);
    }
}

void build_settings(lv_obj_t* root, const UiSnapshot& snapshot) {
    make_ring(root, snapshot.color);
    // Window of five rows centred on the selected one.
    int first = static_cast<int>(snapshot.settings_row) - 2;
    if (first < 0) first = 0;
    if (first > snapshot.settings_count - 5) first = snapshot.settings_count - 5;
    for (int window_row = 0; window_row < 5; ++window_row) {
        const int  row = first + window_row;
        const bool sel = row == snapshot.settings_row;
        char       text[40];
        if (sel && snapshot.settings_editing)
            std::snprintf(text, sizeof(text), "< %s >", snapshot.settings_text[row]);
        else
            std::snprintf(text, sizeof(text), "%s%s", sel ? "> " : "", snapshot.settings_text[row]);
        make_label(root, text, font_medium(),
                   sel ? (snapshot.settings_editing ? kColorWarn : snapshot.color) : kColorDim, 0,
                   -64 + window_row * 32, 170);
    }
}

void build_map(lv_obj_t* root, const UiSnapshot& snapshot) {
    make_ring(root, snapshot.map_fn_layer ? kColorWarn : snapshot.color);
    constexpr int kCell = 54, kGap = 4;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            const int key_index = row * 3 + column;
            const int x         = (column - 1) * (kCell + kGap);
            const int y         = (row - 1) * (kCell + kGap) - 8;
            lv_obj_t* cell = make_box(root, kCell, kCell, snapshot.map_fn_layer ? kColorWarn : kColorCell, 8, x, y);
            char      text[12];
            truncated(text, sizeof(text),
                      snapshot.map_fn_layer ? snapshot.map_fn_labels[key_index] : snapshot.map_labels[key_index], 8);
            make_label(cell, text, font_small(), snapshot.map_fn_layer ? kColorBg : kColorText, 0, 0, kCell - 4);
        }
    }
    make_label(root, snapshot.enc_label, font_small(), kColorDim, 0, 98, 120);
}

void build_test(lv_obj_t* root, const UiSnapshot& snapshot) {
    make_ring(root, kColorWarn);
    if (!snapshot.test_line1[0]) {
        make_label(root, "Test", font_large(), kColorWarn, 0, -20);
        make_label(root, "Press a key or turn", font_small(), kColorDim, 0, 24, 160);
        make_label(root, "Hold knob: exit", font_small(), kColorDim, 0, 44, 160);
        return;
    }
    make_label(root, snapshot.test_line1, font_medium(), kColorText, 0, -22, 170);
    make_label(root, snapshot.test_line2, font_large(), kColorWarn, 0, 22, 170);
}

}  // namespace

void Ui::init() {
    root_ = lv_screen_active();
    lv_obj_set_style_bg_color(root_, C(kColorBg), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
}

// The UI is rebuilt from scratch on every change (cheap at this size); nothing keeps state between frames.
void Ui::render(const UiSnapshot& snapshot) {
    lv_obj_clean(root_);
    switch (snapshot.screen) {
        case Screen::Home: build_home(root_, snapshot, toast_visible_); break;
        case Screen::Selector: build_selector(root_, snapshot); break;
        case Screen::Menu: build_menu(root_, snapshot); break;
        case Screen::Settings: build_settings(root_, snapshot); break;
        case Screen::Map: build_map(root_, snapshot); break;
        case Screen::Test: build_test(root_, snapshot); break;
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

    // Redraw only when something visible changed (power and brightness do not alter the picture).
    UiSnapshot current_frame = snapshot;
    current_frame.power      = Power::Active;
    UiSnapshot shown_frame   = shown_;
    shown_frame.power        = Power::Active;
    if (have_shown_ && !toast_changed && std::memcmp(&current_frame, &shown_frame, sizeof(current_frame)) == 0) return;

    shown_      = snapshot;
    have_shown_ = true;
    render(snapshot);
}
