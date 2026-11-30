// Unit tests for Settings and ProfileStore on an in-memory file system.
#include <cstring>
#include <string>

#include "mem_storage.h"
#include "storage/profile_store.h"
#include "test_util.h"

static std::string simple_profile(const char* id, const char* name = "P") {
    std::string json = std::string(R"({"id":")") + id + R"(","name":")" + name + R"(","keys":[)";
    for (int key_index = 0; key_index < 9; ++key_index)
        json += std::string(key_index ? "," : "") + R"({"label":"x"})";
    return json + "]}";
}

static void first_boot_installs_defaults() {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store(storage, settings);
    store.begin();
    CHECK_EQ(store.count(), kDefaultProfileCount);
    CHECK(store.count() >= 5);
    CHECK_EQ(settings.norder, store.count());
    CHECK(settings.dirty);
    Profile profile;
    CHECK(store.load(0, &profile));
}

static void put_get_delete_roundtrip() {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store(storage, settings);
    store.begin();
    const unsigned    n0 = store.count();
    ParseError        parse_error;
    const std::string json = simple_profile("mine", "Mine");
    CHECK(store.put(json.data(), json.size(), &parse_error));
    CHECK_EQ(store.count(), n0 + 1);
    CHECK_EQ(store.index_of("mine", 4), static_cast<int>(n0));
    char buf[4096];
    CHECK_EQ(store.get_raw("mine", buf, sizeof(buf)), static_cast<int>(json.size()));
    // replace keeps the position
    const std::string renamed_json = simple_profile("mine", "Renamed");
    CHECK(store.put(renamed_json.data(), renamed_json.size(), &parse_error));
    CHECK_EQ(store.count(), n0 + 1);
    CHECK(std::strcmp(store.meta(n0).name, "Renamed") == 0);
    CHECK(store.remove("mine", 4));
    CHECK_EQ(store.count(), n0);
    CHECK_EQ(store.index_of("mine", 4), -1);
}

static void invalid_profile_is_rejected_and_not_stored() {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store(storage, settings);
    store.begin();
    ParseError  parse_error;
    const char* bad = R"({"id":"bad","name":"B","keys":[]})";
    CHECK(!store.put(bad, std::strlen(bad), &parse_error));
    CHECK(std::strcmp(parse_error.path, "keys") == 0);
    CHECK(!storage.exists("/profiles/bad.json"));
}

static void limit_of_16_profiles() {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store(storage, settings);
    store.begin();
    ParseError parse_error;
    int        added = 0;
    for (int profile_number = 0; profile_number < 20; ++profile_number) {
        const std::string json = simple_profile(("p" + std::to_string(profile_number)).c_str());
        if (store.put(json.data(), json.size(), &parse_error)) ++added;
    }
    CHECK_EQ(store.count(), limits::kMaxProfiles);
    CHECK_EQ(added, static_cast<int>(limits::kMaxProfiles - kDefaultProfileCount));
}

static void write_failure_is_reported() {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store(storage, settings);
    store.begin();
    storage.fail_writes = true;
    ParseError        parse_error;
    const std::string json = simple_profile("x");
    CHECK(!store.put(json.data(), json.size(), &parse_error));
    CHECK(std::strstr(parse_error.msg, "storage") != nullptr);
}

static void cannot_delete_last_profile() {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store(storage, settings);
    store.begin();
    while (store.count() > 1)
        CHECK(store.remove(store.meta(0).id, std::strlen(store.meta(0).id)));
    CHECK(!store.remove(store.meta(0).id, std::strlen(store.meta(0).id)));
    CHECK_EQ(store.count(), 1);
}

static void reorder() {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store(storage, settings);
    store.begin();
    char      ids[limits::kMaxProfiles][limits::kIdMax + 1] = {};
    const int profile_count                                 = store.count();
    for (int profile_index = 0; profile_index < profile_count; ++profile_index)
        std::strcpy(ids[profile_index], store.meta(profile_count - 1 - profile_index).id);  // reversed
    const std::string first = ids[0];
    CHECK(store.set_order(ids, static_cast<uint8_t>(profile_count)));
    CHECK(first == store.meta(0).id);
    std::strcpy(ids[1], ids[0]);  // duplicate
    CHECK(!store.set_order(ids, static_cast<uint8_t>(profile_count)));
    CHECK(!store.set_order(ids, 2));  // wrong count
}

static void order_survives_reboot() {
    MemStorage storage;
    Settings   settings;
    {
        ProfileStore store(storage, settings);
        store.begin();
        char      ids[limits::kMaxProfiles][limits::kIdMax + 1] = {};
        const int profile_count                                 = store.count();
        for (int profile_index = 0; profile_index < profile_count; ++profile_index)
            std::strcpy(ids[profile_index], store.meta(profile_count - 1 - profile_index).id);
        CHECK(store.set_order(ids, static_cast<uint8_t>(profile_count)));
        std::strcpy(settings.active, ids[2]);
        CHECK(settings_save(storage, &settings));
    }
    Settings other_settings;
    settings_load(storage, &other_settings);
    ProfileStore ps2(storage, other_settings);
    ps2.begin();
    CHECK(std::strcmp(ps2.meta(0).id, settings.order[0]) == 0);
    CHECK(std::strcmp(other_settings.active, settings.active) == 0);
    CHECK(!other_settings.dirty);
}

static void factory_reset_restores_defaults() {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store(storage, settings);
    store.begin();
    ParseError        parse_error;
    const std::string json = simple_profile("extra");
    CHECK(store.put(json.data(), json.size(), &parse_error));
    CHECK(store.factory_reset());
    CHECK_EQ(store.count(), kDefaultProfileCount);
    CHECK_EQ(store.index_of("extra", 5), -1);
}

static void settings_json_roundtrip_and_validation() {
    Settings settings;
    settings.os         = hidkeys::HostOs::Mac;
    settings.layout     = Layout::ItWin;
    settings.brightness = 40;
    std::strcpy(settings.active, "media");
    char      buf[512];
    const int length = settings_to_json(settings, buf, sizeof(buf));
    CHECK(length > 0);
    Settings loaded_settings;
    CHECK(settings_apply_json(&loaded_settings, buf, static_cast<size_t>(length), true, nullptr, 0));
    CHECK(loaded_settings.os == hidkeys::HostOs::Mac);
    CHECK(loaded_settings.layout == Layout::ItWin);
    CHECK_EQ(loaded_settings.brightness, 40);
    CHECK(std::strcmp(loaded_settings.active, "media") == 0);

    char        err[64];
    const char* bad = R"({"brightness":1000})";
    CHECK(!settings_apply_json(&loaded_settings, bad, std::strlen(bad), false, err, sizeof(err)));
    CHECK_EQ(loaded_settings.brightness, 40);  // unchanged on failure
    const char* part = R"({"os":"linux"})";
    CHECK(settings_apply_json(&loaded_settings, part, std::strlen(part), false, err, sizeof(err)));
    CHECK(loaded_settings.os == hidkeys::HostOs::Linux);
    CHECK_EQ(loaded_settings.brightness, 40);  // partial update leaves other fields

    // Gesture timings and the encoder direction.
    CHECK_EQ(loaded_settings.long_press_ms, 600);
    CHECK_EQ(loaded_settings.key_hold_ms, 400);
    const char* timings = R"({"long_press_ms":800,"hold_ms":250,"enc_invert":false})";
    CHECK(settings_apply_json(&loaded_settings, timings, std::strlen(timings), false, err, sizeof(err)));
    CHECK_EQ(loaded_settings.long_press_ms, 800);
    CHECK_EQ(loaded_settings.key_hold_ms, 250);
    CHECK(!loaded_settings.encoder_invert);
    const char* too_short = R"({"long_press_ms":100})";
    CHECK(!settings_apply_json(&loaded_settings, too_short, std::strlen(too_short), false, err, sizeof(err)));
    CHECK_EQ(loaded_settings.long_press_ms, 800);  // unchanged on failure
    const char* bad_flag = R"({"enc_invert":"yes"})";
    CHECK(!settings_apply_json(&loaded_settings, bad_flag, std::strlen(bad_flag), false, err, sizeof(err)));
    char      round_trip[512];
    const int round_length = settings_to_json(loaded_settings, round_trip, sizeof(round_trip));
    CHECK(round_length > 0);
    CHECK(std::string(round_trip, round_length).find("\"enc_invert\":false") != std::string::npos);
}

int main() {
    first_boot_installs_defaults();
    put_get_delete_roundtrip();
    invalid_profile_is_rejected_and_not_stored();
    limit_of_16_profiles();
    write_failure_is_reported();
    cannot_delete_last_profile();
    reorder();
    order_survives_reboot();
    factory_reset_restores_defaults();
    settings_json_roundtrip_and_validation();
    return test_failures();
}
