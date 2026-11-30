/**
 * @file icons.cpp
 * @brief See icons.h. The order must match kIconNames in storage/profile.h.
 */
#include "ui/icons.h"

#include "lvgl.h"
#include "storage/profile.h"

static const char* const kGlyphs[] = {
    LV_SYMBOL_KEYBOARD,    // keyboard
    LV_SYMBOL_EYE_OPEN,    // bug (no bug symbol in the built-in set)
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
    LV_SYMBOL_BELL,        // star (placeholder)
    LV_SYMBOL_VOLUME_MAX,  // volume
    LV_SYMBOL_DIRECTORY,   // terminal (placeholder)
};

static_assert(sizeof(kGlyphs) / sizeof(kGlyphs[0]) == kIconCount, "icon tables out of sync");

const char* icon_glyph(uint8_t icon) {
    return kGlyphs[icon < kIconCount ? icon : 0];
}
