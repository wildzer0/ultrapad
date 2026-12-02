/**
 * @file stats.cpp
 * @brief See stats.h.
 */
#include "storage/stats.h"

#include <cstdio>

#include "storage/json_view.h"

namespace {
jsmntok_t g_stats_tok[48];  // static: the JSON is small (a few hundred bytes)
}  // namespace

uint32_t Stats::total_key_presses() const {
    uint32_t total = 0;
    for (const uint32_t count : key_presses)
        total += count;
    return total;
}

int Stats::busiest_key() const {
    int best = -1;
    for (int key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
        if (key_presses[key_index] > 0 && (best < 0 || key_presses[key_index] > key_presses[best])) best = key_index;
    }
    return best;
}

int stats_to_json(const Stats& stats, char* out, size_t cap) {
    int length =
        std::snprintf(out, cap,
                      "{\"boots\":%lu,\"powered_s\":%lu,\"knob_steps\":%lu,\"knob_clicks\":%lu,"
                      "\"switches\":%lu,\"keys\":[",
                      static_cast<unsigned long>(stats.boots), static_cast<unsigned long>(stats.powered_s),
                      static_cast<unsigned long>(stats.knob_steps), static_cast<unsigned long>(stats.knob_clicks),
                      static_cast<unsigned long>(stats.profile_switches));
    if (length < 0 || static_cast<size_t>(length) >= cap) return -1;
    for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
        const int written = std::snprintf(out + length, cap - length, "%s%lu", key_index ? "," : "",
                                          static_cast<unsigned long>(stats.key_presses[key_index]));
        if (written < 0 || static_cast<size_t>(length + written) >= cap) return -1;
        length += written;
    }
    if (static_cast<size_t>(length) + 3 > cap) return -1;
    out[length++] = ']';
    out[length++] = '}';
    out[length]   = '\0';
    return length;
}

bool stats_from_json(Stats* stats, const char* json, size_t len) {
    jsmn_parser parser;
    jsmn_init(&parser);
    const int token_count = jsmn_parse(&parser, json, len, g_stats_tok, 48);
    if (token_count < 1 || g_stats_tok[0].type != JSMN_OBJECT) return false;
    JsonView view(json, g_stats_tok, token_count);
    Stats    parsed;  // starts from zero: a missing field means 0
    int32_t  number = 0;
    int      token;
    if ((token = view.find(0, "boots")) >= 0 && view.get_int(token, &number) && number >= 0) parsed.boots = number;
    if ((token = view.find(0, "powered_s")) >= 0 && view.get_int(token, &number) && number >= 0)
        parsed.powered_s = number;
    if ((token = view.find(0, "knob_steps")) >= 0 && view.get_int(token, &number) && number >= 0)
        parsed.knob_steps = number;
    if ((token = view.find(0, "knob_clicks")) >= 0 && view.get_int(token, &number) && number >= 0)
        parsed.knob_clicks = number;
    if ((token = view.find(0, "switches")) >= 0 && view.get_int(token, &number) && number >= 0)
        parsed.profile_switches = number;
    if ((token = view.find(0, "keys")) >= 0 && view.is_array(token)) {
        int cursor = token + 1;
        for (int key_index = 0; key_index < view.at(token).size && key_index < cfg::kKeyCount; ++key_index) {
            if (view.get_int(cursor, &number) && number >= 0) parsed.key_presses[key_index] = number;
            cursor = view.skip(cursor);
        }
    }
    *stats = parsed;
    return true;
}

void stats_load(Storage& storage, Stats* stats) {
    *stats = Stats();
    char      buf[512];
    const int bytes_read = storage.read(kStatsPath, buf, sizeof(buf));
    if (bytes_read > 0 && !stats_from_json(stats, buf, static_cast<size_t>(bytes_read))) *stats = Stats();
    stats->dirty = false;
}

bool stats_save(Storage& storage, Stats* stats) {
    char      buf[512];
    const int length = stats_to_json(*stats, buf, sizeof(buf));
    if (length < 0 || !storage.write(kStatsPath, buf, static_cast<size_t>(length))) return false;
    stats->dirty = false;
    return true;
}

void format_duration(uint32_t seconds, char* out, size_t cap) {
    const unsigned long days = seconds / 86400u, hours = seconds % 86400u / 3600u, minutes = seconds % 3600u / 60u,
                        secs = seconds % 60u;
    if (days > 0)
        std::snprintf(out, cap, "%lud %luh", days, hours);
    else if (hours > 0)
        std::snprintf(out, cap, "%luh %lum", hours, minutes);
    else if (minutes > 0)
        std::snprintf(out, cap, "%lum %lus", minutes, secs);
    else
        std::snprintf(out, cap, "%lus", secs);
}

void format_count(uint32_t count, char* out, size_t cap) {
    if (count < 10000u)
        std::snprintf(out, cap, "%lu", static_cast<unsigned long>(count));
    else if (count < 1000000u)
        std::snprintf(out, cap, "%lu.%luk", static_cast<unsigned long>(count / 1000u),
                      static_cast<unsigned long>(count % 1000u / 100u));
    else
        std::snprintf(out, cap, "%lu.%luM", static_cast<unsigned long>(count / 1000000u),
                      static_cast<unsigned long>(count % 1000000u / 100000u));
}
