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
#include "ui/icons.h"

namespace {

// ---- Look and feel: change these to restyle the whole UI -------------------------------
constexpr uint32_t kColorBg = 0x000000;
constexpr uint32_t kColorText = 0xFFFFFF;
constexpr uint32_t kColorDim = 0x7A7A7A;
constexpr uint32_t kColorCell = 0x1C1C1C;
constexpr uint32_t kColorOk = 0x2EB67D;
constexpr uint32_t kColorWarn = 0xF2A93B;
constexpr uint32_t kToastMs = 700;
constexpr int kRingWidth = 7;

const lv_font_t* font_small() { return &lv_font_montserrat_14; }
const lv_font_t* font_medium() { return &lv_font_montserrat_20; }
const lv_font_t* font_large() { return &lv_font_montserrat_28; }
const lv_font_t* font_icon() { return &lv_font_montserrat_40; }
// -----------------------------------------------------------------------------------------

// Short helpers (C, make_label, make_box, make_ring) keep the screen builders below readable.
lv_color_t C(uint32_t rgb) { return lv_color_hex(rgb); }

lv_obj_t* make_label(lv_obj_t* parent, const char* text, const lv_font_t* font, uint32_t color,
                     int x, int y, int width = 0) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, C(color), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  if (width > 0) {
    lv_obj_set_width(l, width);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
  }
  lv_obj_align(l, LV_ALIGN_CENTER, x, y);
  return l;
}

lv_obj_t* make_box(lv_obj_t* parent, int w, int h, uint32_t bg, int radius, int x, int y) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, C(bg), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, radius, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_align(o, LV_ALIGN_CENTER, x, y);
  return o;
}

void make_ring(lv_obj_t* parent, uint32_t color) {
  lv_obj_t* r = lv_obj_create(parent);
  lv_obj_remove_style_all(r);
  lv_obj_set_size(r, 240, 240);
  lv_obj_set_style_radius(r, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(r, kRingWidth, 0);
  lv_obj_set_style_border_color(r, C(color), 0);
  lv_obj_set_style_border_opa(r, LV_OPA_COVER, 0);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_align(r, LV_ALIGN_CENTER, 0, 0);
}

/** Copy at most `n` bytes without cutting a UTF-8 character in half. */
void truncated(char* dst, size_t cap, const char* src, size_t n) {
  size_t len = std::strlen(src);
  if (len > n) {
    len = n;
    while (len > 0 && (static_cast<unsigned char>(src[len]) & 0xC0) == 0x80) --len;
  }
  if (len >= cap) len = cap - 1;
  std::memcpy(dst, src, len);
  dst[len] = '\0';
}

void status_dots(lv_obj_t* parent, const UiSnapshot& s) {
  if (s.connected) make_box(parent, 8, 8, kColorOk, LV_RADIUS_CIRCLE, 0, -104);
  if (s.remote_test) make_label(parent, "TEST", font_small(), kColorWarn, 0, -88);
}

// ---- Screens ---------------------------------------------------------------------------------

// Each build_* function draws one screen from the snapshot. To ADD a screen: a Screen enum value
// (ui_snapshot.h), a build_ function here, a case in Ui::render(), and App::go()/dispatch for it.
void build_home(lv_obj_t* root, const UiSnapshot& s, bool toast) {
  make_ring(root, s.color);
  status_dots(root, s);
  const bool show_icon = s.home_style != 1;
  const bool show_name = s.home_style != 2;
  if (show_icon) {
    lv_obj_t* i = make_label(root, icon_glyph(s.icon), font_icon(), s.color, 0, s.home_style == 2 ? 0 : -28);
    if (s.home_style == 2) lv_obj_set_style_transform_scale(i, 400, 0);  // 400 = 1.56x
  }
  if (show_name) {
    const bool long_name = std::strlen(s.name) > 10;
    make_label(root, s.name, long_name ? font_medium() : font_large(), kColorText, 0,
               show_icon ? 24 : 0, 170);
  }
  if (s.enc_label[0] && s.home_style == 0) make_label(root, s.enc_label, font_small(), kColorDim, 0, 62);
  if (toast && s.toast[0]) {
    lv_obj_t* box = make_box(root, 170, 34, s.color, 17, 0, 82);
    make_label(box, s.toast, font_medium(), kColorBg, 0, 0, 160);
  }
}

void build_selector(lv_obj_t* root, const UiSnapshot& s) {
  make_ring(root, s.color);
  constexpr int kRadius = 90;
  for (uint8_t i = 0; i < s.sel_count; ++i) {
    const int32_t angle = -90 + i * 360 / s.sel_count;  // starts at the top, clockwise
    const int x = static_cast<int>((lv_trigo_cos(static_cast<int16_t>(angle)) * kRadius) >> 15);
    const int y = static_cast<int>((lv_trigo_sin(static_cast<int16_t>(angle)) * kRadius) >> 15);
    const bool sel = i == s.sel_index;
    make_label(root, icon_glyph(s.sel_icons[i]), sel ? font_large() : font_medium(),
               sel ? kColorText : s.sel_colors[i], x, y);
  }
  make_label(root, icon_glyph(s.sel_icons[s.sel_index]), font_icon(), s.sel_colors[s.sel_index], 0, -14);
  make_label(root, s.sel_name, font_medium(), kColorText, 0, 34, 150);
}

void build_menu(lv_obj_t* root, const UiSnapshot& s) {
  make_ring(root, s.color);
  static const char* const kItems[kMenuItems] = {"Map", "Test", "Settings", "Exit"};
  for (uint8_t i = 0; i < kMenuItems; ++i) {
    const bool sel = i == s.menu_index;
    char text[24];
    std::snprintf(text, sizeof(text), "%s%s", sel ? "> " : "", kItems[i]);
    make_label(root, text, font_large(), sel ? s.color : kColorDim, 0, -60 + i * 40, 170);
  }
}

void build_settings(lv_obj_t* root, const UiSnapshot& s) {
  make_ring(root, s.color);
  // Window of five rows centred on the selected one.
  int first = static_cast<int>(s.settings_row) - 2;
  if (first < 0) first = 0;
  if (first > kSettingsRows - 5) first = kSettingsRows - 5;
  for (int k = 0; k < 5; ++k) {
    const int row = first + k;
    const bool sel = row == s.settings_row;
    char text[40];
    if (sel && s.settings_editing) std::snprintf(text, sizeof(text), "< %s >", s.settings_text[row]);
    else std::snprintf(text, sizeof(text), "%s%s", sel ? "> " : "", s.settings_text[row]);
    make_label(root, text, font_medium(), sel ? (s.settings_editing ? kColorWarn : s.color) : kColorDim, 0,
               -64 + k * 32, 170);
  }
}

void build_map(lv_obj_t* root, const UiSnapshot& s) {
  make_ring(root, s.map_fn_layer ? kColorWarn : s.color);
  constexpr int kCell = 54, kGap = 4;
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) {
      const int k = r * 3 + c;
      const int x = (c - 1) * (kCell + kGap);
      const int y = (r - 1) * (kCell + kGap) - 8;
      lv_obj_t* cell = make_box(root, kCell, kCell, s.map_fn_layer ? kColorWarn : kColorCell, 8, x, y);
      char text[12];
      truncated(text, sizeof(text), s.map_fn_layer ? s.map_fn_labels[k] : s.map_labels[k], 8);
      make_label(cell, text, font_small(), s.map_fn_layer ? kColorBg : kColorText, 0, 0, kCell - 4);
    }
  }
  make_label(root, s.enc_label, font_small(), kColorDim, 0, 98, 120);
}

void build_test(lv_obj_t* root, const UiSnapshot& s) {
  make_ring(root, kColorWarn);
  if (!s.test_line1[0]) {
    make_label(root, "Test", font_large(), kColorWarn, 0, -20);
    make_label(root, "Press a key or turn", font_small(), kColorDim, 0, 24, 160);
    make_label(root, "Hold knob: exit", font_small(), kColorDim, 0, 44, 160);
    return;
  }
  make_label(root, s.test_line1, font_medium(), kColorText, 0, -22, 170);
  make_label(root, s.test_line2, font_large(), kColorWarn, 0, 22, 170);
}

}  // namespace

void Ui::init() {
  root_ = lv_screen_active();
  lv_obj_set_style_bg_color(root_, C(kColorBg), 0);
  lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
  lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
}

// The UI is rebuilt from scratch on every change (cheap at this size); nothing keeps state between frames.
void Ui::render(const UiSnapshot& s) {
  lv_obj_clean(root_);
  switch (s.screen) {
    case Screen::Home: build_home(root_, s, toast_visible_); break;
    case Screen::Selector: build_selector(root_, s); break;
    case Screen::Menu: build_menu(root_, s); break;
    case Screen::Settings: build_settings(root_, s); break;
    case Screen::Map: build_map(root_, s); break;
    case Screen::Test: build_test(root_, s); break;
  }
}

// Decide whether anything visible changed; only then re-render, so an idle pad uses no CPU for drawing.
void Ui::update(const UiSnapshot& s, uint32_t now_ms) {
  // A new toast starts its 700 ms timer; it is only drawn on the Home screen.
  if (s.toast_seq != last_toast_seq_) {
    last_toast_seq_ = s.toast_seq;
    toast_until_ = now_ms + kToastMs;
    toast_visible_ = true;
  }
  bool toast_changed = false;
  if (toast_visible_ && static_cast<int32_t>(now_ms - toast_until_) >= 0) {
    toast_visible_ = false;
    toast_changed = true;
  }

  // Redraw only when something visible changed (power and brightness do not alter the picture).
  UiSnapshot a = s;
  a.power = Power::Active;
  UiSnapshot b = shown_;
  b.power = Power::Active;
  if (have_shown_ && !toast_changed && std::memcmp(&a, &b, sizeof(a)) == 0) return;

  shown_ = s;
  have_shown_ = true;
  render(s);
}
