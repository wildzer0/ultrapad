/**
 * @file icons.cpp
 * @brief See icons.h. The order must match kIconNames in storage/profile.h.
 */
#include "ui/icons.h"

#include <cstring>

#include "lvgl.h"
#include "storage/icon_store.h"
#include "storage/profile.h"
#include "ui/icon_bitmaps.h"

static const char* const kGlyphs[] = {
    LV_SYMBOL_KEYBOARD,    // keyboard
    LV_SYMBOL_EYE_OPEN,    // bug (a bitmap is used instead, see icon_image)
    LV_SYMBOL_PLAY,        // play
    LV_SYMBOL_PAUSE,       // pause
    LV_SYMBOL_NEXT,        // step-over
    LV_SYMBOL_DOWN,        // step-into
    LV_SYMBOL_UP,          // step-out
    LV_SYMBOL_STOP,        // stop
    LV_SYMBOL_BULLET,      // breakpoint
    LV_SYMBOL_AUDIO,       // media
    LV_SYMBOL_IMAGE,       // window
    LV_SYMBOL_LIST,        // code
    LV_SYMBOL_HOME,        // home
    LV_SYMBOL_SETTINGS,    // settings
    LV_SYMBOL_EDIT,        // edit
    LV_SYMBOL_COPY,        // copy
    LV_SYMBOL_BELL,        // star (a bitmap is used instead)
    LV_SYMBOL_VOLUME_MAX,  // volume
    LV_SYMBOL_DIRECTORY,   // terminal (a bitmap is used instead)
};

static_assert(sizeof(kGlyphs) / sizeof(kGlyphs[0]) == kIconCount, "icon tables out of sync");

const char* icon_glyph(uint8_t icon) {
    return kGlyphs[icon < kIconCount ? icon : 0];
}

namespace {
struct BitmapIcon {
    const char*    name;   // as in kIconNames
    const uint8_t* alpha;  // kIconBitmapSize x kIconBitmapSize, one byte per pixel
    lv_image_dsc_t image;  // filled on first use
};
}  // namespace

// The descriptors are built once, on the first call (core 1 is the only caller, so no locking is needed).
const lv_image_dsc_t* icon_image(uint8_t icon) {
    static BitmapIcon bitmap_icons[] = {
        {"bug", kBitmapBug, {}},
        {"star", kBitmapStar, {}},
        {"terminal", kBitmapTerminal, {}},
    };
    static bool ready = false;
    if (!ready) {
        for (BitmapIcon& bitmap_icon : bitmap_icons) {
            std::memset(&bitmap_icon.image, 0, sizeof(bitmap_icon.image));
            bitmap_icon.image.header.magic  = LV_IMAGE_HEADER_MAGIC;
            bitmap_icon.image.header.cf     = LV_COLOR_FORMAT_A8;
            bitmap_icon.image.header.w      = kIconBitmapSize;
            bitmap_icon.image.header.h      = kIconBitmapSize;
            bitmap_icon.image.header.stride = kIconBitmapSize;
            bitmap_icon.image.data_size     = kIconBitmapSize * kIconBitmapSize;
            bitmap_icon.image.data          = bitmap_icon.alpha;
        }
        ready = true;
    }
    if (icon >= kIconCount) return nullptr;
    for (const BitmapIcon& bitmap_icon : bitmap_icons) {
        if (std::strcmp(kIconNames[icon], bitmap_icon.name) == 0) return &bitmap_icon.image;
    }
    return nullptr;
}

// ---- User icons -------------------------------------------------------------------------------------------------

namespace {
const icons::IconStore* g_store = nullptr;
constexpr int           kPool   = 40;  // more than the icons one screen can show (1 + 16 selector, or 9 map cells)
lv_image_dsc_t          g_pool[kPool];
int                     g_pool_used = 0;
}  // namespace

void icons_set_store(const icons::IconStore* store) {
    g_store = store;
}

void icons_begin_frame() {
    g_pool_used = 0;
}

const lv_image_dsc_t* custom_icon_image(const char* id, bool* is_color) {
    icons::View view;
    if (!g_store || !id || !id[0] || !g_store->find(id, &view) || g_pool_used >= kPool) return nullptr;
    lv_image_dsc_t& image = g_pool[g_pool_used++];
    std::memset(&image, 0, sizeof(image));
    const bool color    = view.format == icons::Format::Color;
    image.header.magic  = LV_IMAGE_HEADER_MAGIC;
    image.header.cf     = color ? LV_COLOR_FORMAT_RGB565A8 : LV_COLOR_FORMAT_A8;
    image.header.w      = view.width;
    image.header.h      = view.height;
    image.header.stride = static_cast<uint16_t>(color ? view.width * 2 : view.width);
    image.data_size     = view.size;
    image.data          = view.data;  // straight from flash: nothing is copied
    if (is_color) *is_color = color;
    return &image;
}
