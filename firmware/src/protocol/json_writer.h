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
    void raw(const char* text) {
        for (; *text; ++text)
            put(*text);
    }
    /** Append `len` raw bytes (e.g. an embedded profile). */
    void raw(const char* text, size_t len) {
        for (size_t char_index = 0; char_index < len; ++char_index)
            put(text[char_index]);
    }
    void num(long number) {
        char digits[24];
        std::snprintf(digits, sizeof(digits), "%ld", number);
        raw(digits);
    }
    /** Append a quoted, escaped string. */
    void str(const char* text) {
        put('"');
        for (; *text; ++text) {
            const unsigned char character = static_cast<unsigned char>(*text);
            if (character == '"' || character == '\\') {
                put('\\');
                put(static_cast<char>(character));
            } else if (character == '\n')
                raw("\\n");
            else if (character < 0x20) {
                char escape[8];
                std::snprintf(escape, sizeof(escape), "\\u%04x", character);
                raw(escape);
            } else
                put(static_cast<char>(character));
        }
        put('"');
    }
    void boolean(bool value) { raw(value ? "true" : "false"); }

    bool   overflow() const { return overflow_; }
    size_t size() const { return len_; }

private:
    void put(char character) {
        if (overflow_) return;
        if (len_ + 1 >= cap_) {
            overflow_ = true;
            return;
        }
        buf_[len_++] = character;
        buf_[len_]   = '\0';
    }
    char*  buf_;
    size_t cap_;
    size_t len_      = 0;
    bool   overflow_ = false;
};
