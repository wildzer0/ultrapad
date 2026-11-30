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
	const jsmntok_t& at(int i) const { return tok_[i]; }
	bool             is_object(int i) const { return tok_[i].type == JSMN_OBJECT; }
	bool             is_array(int i) const { return tok_[i].type == JSMN_ARRAY; }
	bool             is_string(int i) const { return tok_[i].type == JSMN_STRING; }
	bool             is_primitive(int i) const { return tok_[i].type == JSMN_PRIMITIVE; }

	/** Raw (still escaped) text of token i and its length. */
	const char* raw(int i) const { return src_ + tok_[i].start; }
	size_t      raw_len(int i) const { return static_cast<size_t>(tok_[i].end - tok_[i].start); }

	/** Index of the token just after the subtree rooted at i. */
	int skip(int i) const {
		int n = tok_[i].size;
		int j = i + 1;
		while (n-- > 0 && j < ntok_)
			j = skip(j);
		return j;
	}

	/** In object `obj`, return the value token of `key`, or -1. */
	int find(int obj, const char* key) const;

	/** True if string token i equals `s`. */
	bool str_equals(int i, const char* s) const;

	/**
   * Copy string token i into dst (NUL-terminated), resolving JSON escapes and
   * encoding \uXXXX as UTF-8. @return length written, or -1 if it does not fit.
   */
	int copy_string(int i, char* dst, size_t cap) const;

	/** Read an integer primitive. @return false if not an integer. */
	bool get_int(int i, int32_t* out) const;

	/** Read true/false. @return false if not a boolean. */
	bool get_bool(int i, bool* out) const;

private:
	const char*      src_;
	const jsmntok_t* tok_;
	int              ntok_;
};
