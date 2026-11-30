/**
 * @file icons.h
 * @brief Maps a profile icon (index into kIconNames) to something LVGL can draw.
 *
 * Most icons are glyphs from LVGL's built-in symbol font (small and sharp). The few that the
 * font does not have (bug, star, terminal) are 48x48 alpha bitmaps drawn by tools/gen_icons.py
 * (icon_bitmaps.cpp, generated) and recoloured with the profile colour.
 *
 * WHERE TO TOUCH: a glyph icon -> the table in icons.cpp; a bitmap icon -> SHAPES in
 * tools/gen_icons.py, then run it again.
 */
#pragma once

#include <cstdint>

#include "lvgl.h"

/** UTF-8 glyph string for `icon` (index into kIconNames). Never null. */
const char* icon_glyph(uint8_t icon);

/** Bitmap of `icon`, or nullptr when the icon is a font glyph (use icon_glyph then). Core 1 only. */
const lv_image_dsc_t* icon_image(uint8_t icon);
