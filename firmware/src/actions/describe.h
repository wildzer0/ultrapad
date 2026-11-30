/**
 * @file describe.h
 * @brief Human-readable one-line description of an Action (Test screen, protocol events).
 *
 * Pure logic. Example outputs: "F10", "PRIMARY+SHIFT+P", "text", "seq", "VOL_UP",
 * "scroll -1", "profile next", "none".
 */
#pragma once

#include <cstddef>

#include "storage/profile.h"

/**
 * Describe `a` into `buf` (always NUL-terminated, truncated if needed).
 * @param p  the profile the action belongs to (needed for profile-id targets)
 */
void describe_action(const Action& action, const Profile& profile, char* buf, size_t cap);
