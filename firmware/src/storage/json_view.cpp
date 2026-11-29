/**
 * @file json_view.cpp
 * @brief See json_view.h.
 */
#include "storage/json_view.h"

#include <cstring>

// Linear search of an object's keys (objects here have a handful of fields). `skip()` jumps over a
// whole value including nested children, because jsmn lays tokens out depth-first.
int JsonView::find(int obj, const char* key) const {
  if (!is_object(obj)) return -1;
  int j = obj + 1;
  for (int n = tok_[obj].size; n > 0 && j < ntok_; --n) {
    const int value = j + 1;
    if (is_string(j) && str_equals(j, key)) return value < ntok_ ? value : -1;
    j = skip(j);
  }
  return -1;
}

bool JsonView::str_equals(int i, const char* s) const {
  if (!is_string(i)) return false;
  return raw_len(i) == std::strlen(s) && std::memcmp(raw(i), s, raw_len(i)) == 0;
}

// One hex digit, or -1.
static int hex(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// Copy a JSON string into `dst`, decoding the escapes (\n \t \" \\ \uXXXX -> UTF-8). Returns the length,
// or -1 if it does not fit / is malformed. Surrogate pairs (emoji) are not supported: the pad only
// types what a keyboard layout can produce anyway.
int JsonView::copy_string(int i, char* dst, size_t cap) const {
  if (!is_string(i) || cap == 0) return -1;
  const char* s = raw(i);
  const size_t n = raw_len(i);
  size_t o = 0;
  auto put = [&](char c) {
    if (o + 1 >= cap) return false;
    dst[o++] = c;
    return true;
  };
  for (size_t k = 0; k < n; ++k) {
    char c = s[k];
    if (c != '\\') {
      if (!put(c)) return -1;
      continue;
    }
    if (++k >= n) return -1;
    switch (s[k]) {
      case 'n': c = '\n'; break;
      case 't': c = '\t'; break;
      case 'r': c = '\r'; break;
      case 'b': c = '\b'; break;
      case 'f': c = '\f'; break;
      case '"': case '\\': case '/': c = s[k]; break;
      case 'u': {
        if (k + 4 >= n) return -1;
        uint32_t cp = 0;
        for (int d = 1; d <= 4; ++d) {
          const int h = hex(s[k + d]);
          if (h < 0) return -1;
          cp = (cp << 4) | static_cast<uint32_t>(h);
        }
        k += 4;
        if (cp < 0x80) {
          if (!put(static_cast<char>(cp))) return -1;
        } else if (cp < 0x800) {
          if (!put(static_cast<char>(0xC0 | (cp >> 6))) ||
              !put(static_cast<char>(0x80 | (cp & 0x3F)))) return -1;
        } else {
          if (!put(static_cast<char>(0xE0 | (cp >> 12))) ||
              !put(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))) ||
              !put(static_cast<char>(0x80 | (cp & 0x3F)))) return -1;
        }
        continue;
      }
      default: return -1;
    }
    if (!put(c)) return -1;
  }
  dst[o] = '\0';
  return static_cast<int>(o);
}

// Strict integer: optional '-', digits only, fits in int32. No floats, no exponent.
bool JsonView::get_int(int i, int32_t* out) const {
  if (!is_primitive(i)) return false;
  const char* s = raw(i);
  const size_t n = raw_len(i);
  size_t k = 0;
  bool neg = false;
  if (k < n && s[k] == '-') { neg = true; ++k; }
  if (k >= n) return false;
  int64_t v = 0;
  for (; k < n; ++k) {
    if (s[k] < '0' || s[k] > '9') return false;
    v = v * 10 + (s[k] - '0');
    if (v > 2147483647) return false;
  }
  *out = static_cast<int32_t>(neg ? -v : v);
  return true;
}

bool JsonView::get_bool(int i, bool* out) const {
  if (!is_primitive(i)) return false;
  if (raw_len(i) == 4 && std::memcmp(raw(i), "true", 4) == 0) { *out = true; return true; }
  if (raw_len(i) == 5 && std::memcmp(raw(i), "false", 5) == 0) { *out = false; return true; }
  return false;
}
