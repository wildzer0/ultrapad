/**
 * @file events.h
 * @brief Unsolicited events sent to the web app (SPEC.md 7, "evt" messages).
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "storage/profile.h"

struct HostEvent {
    enum class Kind : uint8_t { Key, Encoder, EncoderButton, ProfileChanged };
    Kind    kind                   = Kind::Key;
    uint8_t index                  = 0;      ///< Key: 0-based key index
    int8_t  dir                    = 0;      ///< Encoder: +1 / -1
    bool    down                   = false;  ///< Key, EncoderButton
    char    id[limits::kIdMax + 1] = {};     ///< ProfileChanged
};

/**
 * Format an event as one JSON line (without the newline).
 * @return length written, or 0 if cap is too small.
 */
size_t format_event(const HostEvent& host_event, char* out, size_t cap);
