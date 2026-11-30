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
    int cursor = obj + 1;
    for (int remaining = tok_[obj].size; remaining > 0 && cursor < ntok_; --remaining) {
        const int value = cursor + 1;
        if (is_string(cursor) && str_equals(cursor, key)) return value < ntok_ ? value : -1;
        cursor = skip(cursor);
    }
    return -1;
}

bool JsonView::str_equals(int token_index, const char* text) const {
    if (!is_string(token_index)) return false;
    return raw_len(token_index) == std::strlen(text) && std::memcmp(raw(token_index), text, raw_len(token_index)) == 0;
}

// One hex digit, or -1.
static int hex(char character) {
    if (character >= '0' && character <= '9') return character - '0';
    if (character >= 'a' && character <= 'f') return character - 'a' + 10;
    if (character >= 'A' && character <= 'F') return character - 'A' + 10;
    return -1;
}

// Copy a JSON string into `dst`, decoding the escapes (\n \t \" \\ \uXXXX -> UTF-8). Returns the length,
// or -1 if it does not fit / is malformed. Surrogate pairs (emoji) are not supported: the pad only
// types what a keyboard layout can produce anyway.
int JsonView::copy_string(int token_index, char* dst, size_t cap) const {
    if (!is_string(token_index) || cap == 0) return -1;
    const char*  text        = raw(token_index);
    const size_t text_length = raw_len(token_index);
    size_t       out_length  = 0;
    auto         put         = [&](char character) {
        if (out_length + 1 >= cap) return false;
        dst[out_length++] = character;
        return true;
    };
    for (size_t read_pos = 0; read_pos < text_length; ++read_pos) {
        char character = text[read_pos];
        if (character != '\\') {
            if (!put(character)) return -1;
            continue;
        }
        if (++read_pos >= text_length) return -1;
        switch (text[read_pos]) {
            case 'n': character = '\n'; break;
            case 't': character = '\t'; break;
            case 'r': character = '\r'; break;
            case 'b': character = '\b'; break;
            case 'f': character = '\f'; break;
            case '"':
            case '\\':
            case '/': character = text[read_pos]; break;
            case 'u': {
                if (read_pos + 4 >= text_length) return -1;
                uint32_t codepoint = 0;
                for (int digit_index = 1; digit_index <= 4; ++digit_index) {
                    const int hex_value = hex(text[read_pos + digit_index]);
                    if (hex_value < 0) return -1;
                    codepoint = (codepoint << 4) | static_cast<uint32_t>(hex_value);
                }
                read_pos += 4;
                if (codepoint < 0x80) {
                    if (!put(static_cast<char>(codepoint))) return -1;
                } else if (codepoint < 0x800) {
                    if (!put(static_cast<char>(0xC0 | (codepoint >> 6))) ||
                        !put(static_cast<char>(0x80 | (codepoint & 0x3F))))
                        return -1;
                } else {
                    if (!put(static_cast<char>(0xE0 | (codepoint >> 12))) ||
                        !put(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F))) ||
                        !put(static_cast<char>(0x80 | (codepoint & 0x3F))))
                        return -1;
                }
                continue;
            }
            default: return -1;
        }
        if (!put(character)) return -1;
    }
    dst[out_length] = '\0';
    return static_cast<int>(out_length);
}

// Strict integer: optional '-', digits only, fits in int32. No floats, no exponent.
bool JsonView::get_int(int token_index, int32_t* out) const {
    if (!is_primitive(token_index)) return false;
    const char*  text        = raw(token_index);
    const size_t text_length = raw_len(token_index);
    size_t       read_pos    = 0;
    bool         neg         = false;
    if (read_pos < text_length && text[read_pos] == '-') {
        neg = true;
        ++read_pos;
    }
    if (read_pos >= text_length) return false;
    int64_t value = 0;
    for (; read_pos < text_length; ++read_pos) {
        if (text[read_pos] < '0' || text[read_pos] > '9') return false;
        value = value * 10 + (text[read_pos] - '0');
        if (value > 2147483647) return false;
    }
    *out = static_cast<int32_t>(neg ? -value : value);
    return true;
}

bool JsonView::get_bool(int token_index, bool* out) const {
    if (!is_primitive(token_index)) return false;
    if (raw_len(token_index) == 4 && std::memcmp(raw(token_index), "true", 4) == 0) {
        *out = true;
        return true;
    }
    if (raw_len(token_index) == 5 && std::memcmp(raw(token_index), "false", 5) == 0) {
        *out = false;
        return true;
    }
    return false;
}
