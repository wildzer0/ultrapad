/**
 * @file icons.h
 * @brief Maps a profile icon (index into kIconNames) to something LVGL can draw.
 *
 * WHERE TO TOUCH: to change how an icon looks, edit the table in icons.cpp. Today
 * every icon is a glyph from LVGL's built-in symbol font, which keeps the firmware
 * small; to use custom bitmaps later, return an image instead of a glyph here.
 */
#pragma once

#include <cstdint>

/** UTF-8 glyph string for `icon` (index into kIconNames). Never null. */
const char* icon_glyph(uint8_t icon);
