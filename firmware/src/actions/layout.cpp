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
  uint8_t mods;
  uint8_t usage;
};

// Linear search: tables are tiny and this runs only while typing a text (one char per 6 ms).
bool find(const Entry* t, size_t n, uint32_t cp, KeyStroke* out) {
  for (size_t i = 0; i < n; ++i) {
    if (t[i].cp == cp) {
      *out = {t[i].mods, t[i].usage};
      return true;
    }
  }
  return false;
}
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

// Characters that are the same on every layout we support (letters, digits, white space).
// Letters, digits and white space are the same on every layout we support.
bool common(uint32_t cp, KeyStroke* out) {
  if (cp >= 'a' && cp <= 'z') { *out = {0, static_cast<uint8_t>(0x04 + (cp - 'a'))}; return true; }
  if (cp >= 'A' && cp <= 'Z') { *out = {kShift, static_cast<uint8_t>(0x04 + (cp - 'A'))}; return true; }
  if (cp >= '1' && cp <= '9') { *out = {0, static_cast<uint8_t>(0x1E + (cp - '1'))}; return true; }
  if (cp == '0') { *out = {0, 0x27}; return true; }
  if (cp == ' ') { *out = {0, 0x2C}; return true; }
  if (cp == '\n') { *out = {0, 0x28}; return true; }
  if (cp == '\t') { *out = {0, 0x2B}; return true; }
  return false;
}

// US layout (ANSI): symbols.
// US (ANSI) layout symbols. Each row is a pair: the plain and the shifted character of a key.
const Entry kUs[] = {
    {'!', kShift, 0x1E}, {'@', kShift, 0x1F}, {'#', kShift, 0x20}, {'$', kShift, 0x21},
    {'%', kShift, 0x22}, {'^', kShift, 0x23}, {'&', kShift, 0x24}, {'*', kShift, 0x25},
    {'(', kShift, 0x26}, {')', kShift, 0x27}, {'-', 0, 0x2D},      {'_', kShift, 0x2D},
    {'=', 0, 0x2E},      {'+', kShift, 0x2E}, {'[', 0, 0x2F},      {'{', kShift, 0x2F},
    {']', 0, 0x30},      {'}', kShift, 0x30}, {'\\', 0, 0x31},     {'|', kShift, 0x31},
    {';', 0, 0x33},      {':', kShift, 0x33}, {'\'', 0, 0x34},     {'"', kShift, 0x34},
    {'`', 0, 0x35},      {'~', kShift, 0x35}, {',', 0, 0x36},      {'<', kShift, 0x36},
    {'.', 0, 0x37},      {'>', kShift, 0x37}, {'/', 0, 0x38},      {'?', kShift, 0x38},
};

// Italian layout, symbols that exist on both Windows and macOS (no AltGr / Option needed).
// Italian layout symbols shared by Windows and macOS (no AltGr / Option needed). Usage 0x64 is the
// extra key next to left Shift on ISO keyboards (< >).
const Entry kItBase[] = {
    {'!', kShift, 0x1E}, {'"', kShift, 0x1F}, {0xA3 /*£*/, kShift, 0x20}, {'$', kShift, 0x21},
    {'%', kShift, 0x22}, {'&', kShift, 0x23}, {'/', kShift, 0x24},
    {'(', kShift, 0x25}, {')', kShift, 0x26}, {'=', kShift, 0x27},
    {'\'', 0, 0x2D},     {'?', kShift, 0x2D},
    {0xEC /*ì*/, 0, 0x2E}, {'^', kShift, 0x2E},
    {0xE8 /*è*/, 0, 0x2F}, {0xE9 /*é*/, kShift, 0x2F},
    {'+', 0, 0x30},      {'*', kShift, 0x30},
    {0xF9 /*ù*/, 0, 0x32}, {0xA7 /*§*/, kShift, 0x32},
    {0xF2 /*ò*/, 0, 0x33}, {0xE7 /*ç*/, kShift, 0x33},
    {0xE0 /*à*/, 0, 0x34}, {0xB0 /*°*/, kShift, 0x34},
    {',', 0, 0x36},      {';', kShift, 0x36}, {'.', 0, 0x37},      {':', kShift, 0x37},
    {'-', 0, 0x38},      {'_', kShift, 0x38}, {'<', 0, 0x64},      {'>', kShift, 0x64},
};

// Italian Windows layout: symbols that need AltGr.
// Italian Windows symbols that need AltGr (right Alt). Verify ` and ~ on a real PC (test-hardware.md).
const Entry kItWinAltGr[] = {
    {'\\', 0, 0x35},  {'|', kShift, 0x35},
    {'[', kModAltGr, 0x2F},  {'{', kModAltGr | kShift, 0x2F},
    {']', kModAltGr, 0x30},  {'}', kModAltGr | kShift, 0x30},
    {'@', kModAltGr, 0x33},  {'#', kModAltGr, 0x34},
    {'~', kModAltGr, 0x2E},  {'`', kModAltGr, 0x2D},
    {0x20AC /*€*/, kModAltGr, 0x08},
};

}  // namespace

// Which key press types the Unicode code point `cp` on `layout`. Returns false if it cannot be
// typed there: the macro runner then skips the character. To add a layout: add its tables above,
// a Layout enum value (layout.h), the "layout" names in storage/settings.cpp, the web app Settings.
bool char_to_stroke(Layout layout, uint32_t cp, KeyStroke* out) {
  if (common(cp, out)) return true;
  switch (layout) {
    case Layout::Us:
      return find(kUs, COUNT(kUs), cp, out);
    case Layout::ItWin:
      return find(kItBase, COUNT(kItBase), cp, out) || find(kItWinAltGr, COUNT(kItWinAltGr), cp, out);
    case Layout::ItMac:
      // Symbols that need Option on the Italian Mac layout ([ ] { } @ # ~ \ | ` and the euro
      // sign) are intentionally NOT mapped until verified on a real Mac (docs/test-hardware.md).
      return find(kItBase, COUNT(kItBase), cp, out);
  }
  return false;
}

// Decode one UTF-8 sequence. Malformed input yields U+FFFD and consumes ONE byte, so a bad byte
// can never make the text runner loop or skip valid characters.
size_t utf8_next(const char* s, size_t n, uint32_t* cp) {
  if (n == 0) { *cp = 0; return 0; }
  const uint8_t c = static_cast<uint8_t>(s[0]);
  if (c < 0x80) { *cp = c; return 1; }
  size_t len = 0;
  uint32_t v = 0;
  if ((c & 0xE0) == 0xC0) { len = 2; v = c & 0x1F; }
  else if ((c & 0xF0) == 0xE0) { len = 3; v = c & 0x0F; }
  else if ((c & 0xF8) == 0xF0) { len = 4; v = c & 0x07; }
  else { *cp = 0xFFFD; return 1; }
  if (n < len) { *cp = 0xFFFD; return 1; }
  for (size_t i = 1; i < len; ++i) {
    const uint8_t cc = static_cast<uint8_t>(s[i]);
    if ((cc & 0xC0) != 0x80) { *cp = 0xFFFD; return 1; }
    v = (v << 6) | (cc & 0x3F);
  }
  *cp = v;
  return len;
}
