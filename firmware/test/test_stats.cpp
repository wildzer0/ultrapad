// Unit tests for storage/stats (JSON round trip, formatting).
#include <cstring>

#include "mem_storage.h"
#include "storage/stats.h"
#include "test_util.h"

static void json_round_trip() {
    Stats stats;
    stats.boots            = 7;
    stats.powered_s        = 123456;
    stats.knob_steps       = 99;
    stats.knob_clicks      = 5;
    stats.profile_switches = 3;
    stats.key_presses[0]   = 10;
    stats.key_presses[8]   = 4000000;
    char      length_buf[512];
    const int length = stats_to_json(stats, length_buf, sizeof(length_buf));
    CHECK(length > 0);
    Stats parsed;
    CHECK(stats_from_json(&parsed, length_buf, static_cast<size_t>(length)));
    CHECK_EQ(parsed.boots, 7u);
    CHECK_EQ(parsed.powered_s, 123456u);
    CHECK_EQ(parsed.knob_steps, 99u);
    CHECK_EQ(parsed.knob_clicks, 5u);
    CHECK_EQ(parsed.profile_switches, 3u);
    CHECK_EQ(parsed.key_presses[0], 10u);
    CHECK_EQ(parsed.key_presses[8], 4000000u);
    CHECK_EQ(parsed.total_key_presses(), 4000010u);
    CHECK_EQ(parsed.busiest_key(), 8);
    char tiny[8];
    CHECK_EQ(stats_to_json(stats, tiny, sizeof(tiny)), -1);
}

static void broken_files_mean_zeros() {
    MemStorage storage;
    Stats      stats;
    stats_load(storage, &stats);  // missing file
    CHECK_EQ(stats.boots, 0u);
    CHECK_EQ(stats.busiest_key(), -1);
    storage.files["/stats.json"] = "{not json";
    stats.boots                  = 5;
    stats_load(storage, &stats);
    CHECK_EQ(stats.boots, 0u);
    storage.files["/stats.json"] = R"({"boots":2,"keys":[1,2]})";  // partial: the rest stays 0
    stats_load(storage, &stats);
    CHECK_EQ(stats.boots, 2u);
    CHECK_EQ(stats.key_presses[1], 2u);
    CHECK_EQ(stats.key_presses[2], 0u);
    CHECK(!stats.dirty);
    CHECK(stats_save(storage, &stats));
    CHECK(storage.files["/stats.json"].find("\"boots\":2") != std::string::npos);
}

static void formatting() {
    char text[16];
    format_duration(45, text, sizeof(text));
    CHECK(std::strcmp(text, "45s") == 0);
    format_duration(725, text, sizeof(text));
    CHECK(std::strcmp(text, "12m 5s") == 0);
    format_duration(2 * 3600 + 14 * 60 + 9, text, sizeof(text));
    CHECK(std::strcmp(text, "2h 14m") == 0);
    format_duration(3 * 86400 + 4 * 3600, text, sizeof(text));
    CHECK(std::strcmp(text, "3d 4h") == 0);
    format_count(812, text, sizeof(text));
    CHECK(std::strcmp(text, "812") == 0);
    format_count(12345, text, sizeof(text));
    CHECK(std::strcmp(text, "12.3k") == 0);
    format_count(2400000, text, sizeof(text));
    CHECK(std::strcmp(text, "2.4M") == 0);
}

int main() {
    json_round_trip();
    broken_files_mean_zeros();
    formatting();
    return test_failures();
}
