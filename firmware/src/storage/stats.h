/**
 * @file stats.h
 * @brief Usage statistics (/stats.json): powered-on time, boots, key presses, knob steps.
 *
 * Pure data + JSON, no SDK, unit-tested on the PC. App counts events and adds the elapsed seconds;
 * the totals live in flash, written at most every kStatsSaveEveryS seconds (a flash write pauses the
 * LCD core, and the flash has a limited number of erase cycles), never while a macro is typing.
 * A power loss therefore forgets at most the last few minutes.
 *
 * WHERE TO TOUCH: a new counter -> add a field here, read/write it in stats.cpp, count it in
 * app/app.cpp and show it in the Stats screen (App::refresh_snapshot + ui/screens.cpp).
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "config.h"
#include "storage/storage.h"

struct Stats {
    uint32_t boots                       = 0;  ///< power-ups
    uint32_t powered_s                   = 0;  ///< seconds the pad has been powered (all sessions)
    uint32_t key_presses[cfg::kKeyCount] = {};
    uint32_t knob_steps                  = 0;  ///< detents turned
    uint32_t knob_clicks                 = 0;  ///< presses of the knob button
    uint32_t profile_switches            = 0;
    bool     dirty                       = false;  ///< something changed since the last save

    /** Sum of all key counters. */
    uint32_t total_key_presses() const;
    /** Index (0-based) of the most used key, or -1 if no key was ever pressed. */
    int busiest_key() const;
};

constexpr const char* kStatsPath       = "/stats.json";
constexpr uint32_t    kStatsSaveEveryS = 600;  ///< minimum seconds between two flash writes

/** Serialise. @return length written, or -1 if cap is too small. */
int stats_to_json(const Stats& stats, char* out, size_t cap);
/** Parse; a missing field keeps its default. @return false on invalid JSON (stats unchanged). */
bool stats_from_json(Stats* stats, const char* json, size_t len);
/** Load /stats.json (zeros if missing or broken). */
void stats_load(Storage& storage, Stats* stats);
/** Save /stats.json and clear `dirty`. @return false if the write failed. */
bool stats_save(Storage& storage, Stats* stats);

/** "45s", "12m 5s", "2h 14m", "3d 4h": a duration that always fits in 13 characters. */
void format_duration(uint32_t seconds, char* out, size_t cap);
/** "812", "12.3k", "1.2M": a counter that fits in 7 characters (for the key heat map). */
void format_count(uint32_t count, char* out, size_t cap);
