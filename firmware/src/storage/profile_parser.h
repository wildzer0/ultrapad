/**
 * @file profile_parser.h
 * @brief JSON -> Profile, with validation. Pure logic, no SDK, no allocation.
 *
 * The rules enforced here must match schema/profile.schema.json (the single
 * source of truth shared with the web app). When you change one, change the
 * other and add a case to test/test_profile_parser.cpp.
 */
#pragma once

#include <cstddef>

#include "storage/profile.h"

/** Where and why a profile was rejected, e.g. path = "keys[3].tap.keys". */
struct ParseError {
    char path[64] = {};
    char msg[64]  = {};
};

/**
 * Parse and validate one profile.
 * Not re-entrant: uses a static token buffer (core 0 only).
 * @param json  profile text (need not be NUL-terminated)
 * @param len   length in bytes (<= limits::kMaxProfileBytes)
 * @param out   filled on success; contents unspecified on failure
 * @param err   optional; filled on failure
 * @return true if valid
 */
bool parse_profile(const char* json, size_t len, Profile* out, ParseError* err);

/** @return true if `id` is 1..kIdMax chars of [a-z0-9_-]. */
bool is_valid_profile_id(const char* id, size_t len);
