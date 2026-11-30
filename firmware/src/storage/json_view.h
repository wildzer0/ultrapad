/**
 * @file json_view.h
 * @brief Thin, allocation-free helpers over the jsmn token array.
 *
 * jsmn only tokenizes; this wrapper adds "find key in object", "skip subtree",
 * string copy with unescape, and integer reading. Tokens live in a caller-owned
 * array, so nothing here allocates.
 */
#pragma once

#include <cstddef>
#include <cstdint>

// jsmn is a header-only library whose functions are static: silence "unused" in files
// that only need the token types.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define JSMN_STATIC
#include "jsmn.h"
#pragma GCC diagnostic pop

class JsonView {
public:
    JsonView(const char* src, const jsmntok_t* tok, int ntok) : src_(src), tok_(tok), ntok_(ntok) {}

    int              count() const { return ntok_; }
    const jsmntok_t& at(int token_index) const { return tok_[token_index]; }
    bool             is_object(int token_index) const { return tok_[token_index].type == JSMN_OBJECT; }
    bool             is_array(int token_index) const { return tok_[token_index].type == JSMN_ARRAY; }
    bool             is_string(int token_index) const { return tok_[token_index].type == JSMN_STRING; }
    bool             is_primitive(int token_index) const { return tok_[token_index].type == JSMN_PRIMITIVE; }

    /** Raw (still escaped) text of token i and its length. */
    const char* raw(int token_index) const { return src_ + tok_[token_index].start; }
    size_t      raw_len(int token_index) const {
        return static_cast<size_t>(tok_[token_index].end - tok_[token_index].start);
    }

    /** Index of the token just after the subtree rooted at i. */
    int skip(int token_index) const {
        int child_count = tok_[token_index].size;
        int cursor      = token_index + 1;
        while (child_count-- > 0 && cursor < ntok_)
            cursor = skip(cursor);
        return cursor;
    }

    /** In object `obj`, return the value token of `key`, or -1. */
    int find(int obj, const char* key) const;

    /** True if string token i equals `s`. */
    bool str_equals(int token_index, const char* text) const;

    /**
   * Copy string token i into dst (NUL-terminated), resolving JSON escapes and
   * encoding \uXXXX as UTF-8. @return length written, or -1 if it does not fit.
   */
    int copy_string(int token_index, char* dst, size_t cap) const;

    /** Read an integer primitive. @return false if not an integer. */
    bool get_int(int token_index, int32_t* out) const;

    /** Read true/false. @return false if not a boolean. */
    bool get_bool(int token_index, bool* out) const;

private:
    const char*      src_;
    const jsmntok_t* tok_;
    int              ntok_;
};
