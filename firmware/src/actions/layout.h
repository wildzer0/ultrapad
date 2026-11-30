/**
 * @file layout.h
 * @brief Character -> key stroke tables for `text` actions (SPEC.md 5.4).
 *
 * `keys` actions send physical key codes and are layout independent; `text`
 * actions must know which key (and modifiers) produces each character on the
 * layout selected on the PC.
 *
 * WHERE TO TOUCH: to add a layout, add a value to Layout, a branch in
 * char_to_stroke() (layout.cpp) and a test in test/test_executor.cpp.
 */
#pragma once

#include <cstddef>
#include <cstdint>

enum class Layout : uint8_t {
    Us    = 0,
    ItWin = 1,
    ItMac = 2,  ///< conservative: symbols that need Option are not typed (see layout.cpp)
};

/** HID modifier bit for AltGr / right Alt. */
constexpr uint8_t kModAltGr = 0x40;

struct KeyStroke {
    uint8_t mods;   ///< raw HID modifier byte
    uint8_t usage;  ///< HID keyboard usage
};

/**
 * Map a Unicode code point to the stroke that types it.
 * @return false if the character cannot be typed on this layout.
 */
bool char_to_stroke(Layout layout, uint32_t codepoint, KeyStroke* out);

/**
 * Decode one UTF-8 code point from s[0..n).
 * @param cp  receives the code point (0xFFFD on malformed input)
 * @return    bytes consumed (>= 1 when n > 0)
 */
size_t utf8_next(const char* text, size_t length, uint32_t* codepoint);
