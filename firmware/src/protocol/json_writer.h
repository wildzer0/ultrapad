/**
 * @file json_writer.h
 * @brief Tiny append-only JSON writer into a fixed buffer. No allocation.
 *
 * Usage: JsonWriter w(buf, cap); w.raw("{\"id\":"); w.num(3); ... if (w.overflow()) ...
 * Every call becomes a no-op after an overflow, so you check once at the end.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>

class JsonWriter {
 public:
  JsonWriter(char* buf, size_t cap) : buf_(buf), cap_(cap) {
    if (cap_) buf_[0] = '\0';
  }

  /** Append raw text (caller guarantees it is valid JSON). */
  void raw(const char* s) {
    for (; *s; ++s) put(*s);
  }
  /** Append `len` raw bytes (e.g. an embedded profile). */
  void raw(const char* s, size_t len) {
    for (size_t i = 0; i < len; ++i) put(s[i]);
  }
  void num(long v) {
    char t[24];
    std::snprintf(t, sizeof(t), "%ld", v);
    raw(t);
  }
  /** Append a quoted, escaped string. */
  void str(const char* s) {
    put('"');
    for (; *s; ++s) {
      const unsigned char c = static_cast<unsigned char>(*s);
      if (c == '"' || c == '\\') { put('\\'); put(static_cast<char>(c)); }
      else if (c == '\n') raw("\\n");
      else if (c < 0x20) { char t[8]; std::snprintf(t, sizeof(t), "\\u%04x", c); raw(t); }
      else put(static_cast<char>(c));
    }
    put('"');
  }
  void boolean(bool b) { raw(b ? "true" : "false"); }

  bool overflow() const { return overflow_; }
  size_t size() const { return len_; }

 private:
  void put(char c) {
    if (overflow_) return;
    if (len_ + 1 >= cap_) { overflow_ = true; return; }
    buf_[len_++] = c;
    buf_[len_] = '\0';
  }
  char* buf_;
  size_t cap_;
  size_t len_ = 0;
  bool overflow_ = false;
};
