/**
 * @file layout.cpp
 * @brief See layout.h.
 */
#include "actions/layout.h"

namespace {

// HID modifier bit for (left) Shift; kModAltGr comes from layout.h.
constexpr uint8_t kShift = 0x02;

// One typeable character: the key (HID usage) and the modifiers that produce it on a layout.
struct Entry {
    uint32_t cp;
    uint8_t  mods;
    uint8_t  usage;
};

// Linear search: tables are tiny and this runs only while typing a text (one char per 6 ms).
bool find(const Entry* table, size_t entry_count, uint32_t codepoint, KeyStroke* out) {
    for (size_t entry_index = 0; entry_index < entry_count; ++entry_index) {
        if (table[entry_index].cp == codepoint) {
            *out = {table[entry_index].mods, table[entry_index].usage};
            return true;
        }
    }
    return false;
}
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

// Characters that are the same on every layout we support (letters, digits, white space).
// Letters, digits and white space are the same on every layout we support.
bool common(uint32_t codepoint, KeyStroke* out) {
    if (codepoint >= 'a' && codepoint <= 'z') {
        *out = {0, static_cast<uint8_t>(0x04 + (codepoint - 'a'))};
        return true;
    }
    if (codepoint >= 'A' && codepoint <= 'Z') {
        *out = {kShift, static_cast<uint8_t>(0x04 + (codepoint - 'A'))};
        return true;
    }
    if (codepoint >= '1' && codepoint <= '9') {
        *out = {0, static_cast<uint8_t>(0x1E + (codepoint - '1'))};
        return true;
    }
    if (codepoint == '0') {
        *out = {0, 0x27};
        return true;
    }
    if (codepoint == ' ') {
        *out = {0, 0x2C};
        return true;
    }
    if (codepoint == '\n') {
        *out = {0, 0x28};
        return true;
    }
    if (codepoint == '\t') {
        *out = {0, 0x2B};
        return true;
    }
    return false;
}

// US layout (ANSI): symbols.
// US (ANSI) layout symbols. Each row is a pair: the plain and the shifted character of a key.
const Entry kUs[] = {
    {'!', kShift, 0x1E}, {'@', kShift, 0x1F}, {'#', kShift, 0x20}, {'$', kShift, 0x21}, {'%', kShift, 0x22},
    {'^', kShift, 0x23}, {'&', kShift, 0x24}, {'*', kShift, 0x25}, {'(', kShift, 0x26}, {')', kShift, 0x27},
    {'-', 0, 0x2D},      {'_', kShift, 0x2D}, {'=', 0, 0x2E},      {'+', kShift, 0x2E}, {'[', 0, 0x2F},
    {'{', kShift, 0x2F}, {']', 0, 0x30},      {'}', kShift, 0x30}, {'\\', 0, 0x31},     {'|', kShift, 0x31},
    {';', 0, 0x33},      {':', kShift, 0x33}, {'\'', 0, 0x34},     {'"', kShift, 0x34}, {'`', 0, 0x35},
    {'~', kShift, 0x35}, {',', 0, 0x36},      {'<', kShift, 0x36}, {'.', 0, 0x37},      {'>', kShift, 0x37},
    {'/', 0, 0x38},      {'?', kShift, 0x38},
};

// Italian layout, symbols that exist on both Windows and macOS (no AltGr / Option needed).
// Italian layout symbols shared by Windows and macOS (no AltGr / Option needed). Usage 0x64 is the
// extra key next to left Shift on ISO keyboards (< >).
const Entry kItBase[] = {
    {'!', kShift, 0x1E},
    {'"', kShift, 0x1F},
    {0xA3 /*£*/, kShift, 0x20},
    {'$', kShift, 0x21},
    {'%', kShift, 0x22},
    {'&', kShift, 0x23},
    {'/', kShift, 0x24},
    {'(', kShift, 0x25},
    {')', kShift, 0x26},
    {'=', kShift, 0x27},
    {'\'', 0, 0x2D},
    {'?', kShift, 0x2D},
    {0xEC /*ì*/, 0, 0x2E},
    {'^', kShift, 0x2E},
    {0xE8 /*è*/, 0, 0x2F},
    {0xE9 /*é*/, kShift, 0x2F},
    {'+', 0, 0x30},
    {'*', kShift, 0x30},
    {0xF9 /*ù*/, 0, 0x32},
    {0xA7 /*§*/, kShift, 0x32},
    {0xF2 /*ò*/, 0, 0x33},
    {0xE7 /*ç*/, kShift, 0x33},
    {0xE0 /*à*/, 0, 0x34},
    {0xB0 /*°*/, kShift, 0x34},
    {',', 0, 0x36},
    {';', kShift, 0x36},
    {'.', 0, 0x37},
    {':', kShift, 0x37},
    {'-', 0, 0x38},
    {'_', kShift, 0x38},
    {'<', 0, 0x64},
    {'>', kShift, 0x64},
};

// Italian Windows layout: symbols that need AltGr.
// Italian Windows symbols that need AltGr (right Alt). Verify ` and ~ on a real PC (test-hardware.md).
const Entry kItWinAltGr[] = {
    {'\\', 0, 0x35},
    {'|', kShift, 0x35},
    {'[', kModAltGr, 0x2F},
    {'{', kModAltGr | kShift, 0x2F},
    {']', kModAltGr, 0x30},
    {'}', kModAltGr | kShift, 0x30},
    {'@', kModAltGr, 0x33},
    {'#', kModAltGr, 0x34},
    {'~', kModAltGr, 0x2E},
    {'`', kModAltGr, 0x2D},
    {0x20AC /*€*/, kModAltGr, 0x08},
};

// Italian macOS layout: symbols typed with Option (left Alt, HID modifier bit 0x04) on the accented keys.
// Only the ones that are certain are mapped. NOT mapped on purpose, until checked on a real Mac
// (docs/test-hardware.md): ~ \ | ` and the euro sign. A wrong table would type the wrong character
// silently, while an unmapped character is skipped.
constexpr uint8_t kOption        = 0x04;
const Entry       kItMacOption[] = {
    {'@', kOption, 0x33},           // Option + ò
    {'#', kOption, 0x34},           // Option + à
    {'[', kOption, 0x2F},           // Option + è
    {']', kOption, 0x30},           // Option + +
    {'{', kOption | kShift, 0x2F},  // Option + Shift + è
    {'}', kOption | kShift, 0x30},  // Option + Shift + +
};

}  // namespace

// Which key press types the Unicode code point `cp` on `layout`. Returns false if it cannot be
// typed there: the macro runner then skips the character. To add a layout: add its tables above,
// a Layout enum value (layout.h), the "layout" names in storage/settings.cpp, the web app Settings.
bool char_to_stroke(Layout layout, uint32_t codepoint, KeyStroke* out) {
    if (common(codepoint, out)) return true;
    switch (layout) {
        case Layout::Us: return find(kUs, COUNT(kUs), codepoint, out);
        case Layout::ItWin:
            return find(kItBase, COUNT(kItBase), codepoint, out) ||
                   find(kItWinAltGr, COUNT(kItWinAltGr), codepoint, out);
        case Layout::ItMac:
            return find(kItBase, COUNT(kItBase), codepoint, out) ||
                   find(kItMacOption, COUNT(kItMacOption), codepoint, out);
    }
    return false;
}

// Decode one UTF-8 sequence. Malformed input yields U+FFFD and consumes ONE byte, so a bad byte
// can never make the text runner loop or skip valid characters.
size_t utf8_next(const char* text, size_t length, uint32_t* codepoint) {
    if (length == 0) {
        *codepoint = 0;
        return 0;
    }
    const uint8_t lead_byte = static_cast<uint8_t>(text[0]);
    if (lead_byte < 0x80) {
        *codepoint = lead_byte;
        return 1;
    }
    size_t   len   = 0;
    uint32_t value = 0;
    if ((lead_byte & 0xE0) == 0xC0) {
        len   = 2;
        value = lead_byte & 0x1F;
    } else if ((lead_byte & 0xF0) == 0xE0) {
        len   = 3;
        value = lead_byte & 0x0F;
    } else if ((lead_byte & 0xF8) == 0xF0) {
        len   = 4;
        value = lead_byte & 0x07;
    } else {
        *codepoint = 0xFFFD;
        return 1;
    }
    if (length < len) {
        *codepoint = 0xFFFD;
        return 1;
    }
    for (size_t byte_index = 1; byte_index < len; ++byte_index) {
        const uint8_t continuation_byte = static_cast<uint8_t>(text[byte_index]);
        if ((continuation_byte & 0xC0) != 0x80) {
            *codepoint = 0xFFFD;
            return 1;
        }
        value = (value << 6) | (continuation_byte & 0x3F);
    }
    *codepoint = value;
    return len;
}
