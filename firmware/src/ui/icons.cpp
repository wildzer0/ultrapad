/**
 * @file icons.cpp
 * @brief See icons.h. The order must match kIconNames in storage/profile.h.
 */
#include "ui/icons.h"

#include <cstring>

#include "lvgl.h"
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
