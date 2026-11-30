/**
 * @file gc9a01.h
 * @brief Driver for the GC9A01 round 240x240 LCD on SPI1 (pins in config.h). LCD core only.
 *
 * Pixels are RGB565. The SPI is switched to 16-bit frames while pixels are sent, so the
 * little-endian values produced by LVGL go out most-significant byte first, as the
 * controller expects, with no byte swapping.
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace gc9a01 {

constexpr int kWidth  = 240;
constexpr int kHeight = 240;

/** Initialise pins, SPI, DMA and the controller. Blocks ~150 ms. */
void init();

/** Rotate the picture: 0 or 180 degrees. */
void set_rotation(uint16_t degrees);

/** Backlight brightness in percent (0 = off). */
void set_backlight(uint8_t percent);

/** Draws the diagnostic pattern (see cfg::kLcdSelfTest) and never returns. Core 1 only. */
void self_test();

/** Callback invoked (from the DMA interrupt) when a flush has finished. */
using FlushDone = void (*)();

/**
 * Start sending a window of RGB565 pixels with DMA (non-blocking).
 * @param px  (x2-x1+1)*(y2-y1+1) pixels; must stay valid until FlushDone is called
 */
void flush(int left, int top, int right, int bottom, const uint16_t* pixels, FlushDone done);

}  // namespace gc9a01
