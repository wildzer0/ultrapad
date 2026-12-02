// Unit tests for the serial protocol, on an in-memory file system.
#include <cstring>
#include <string>

#include "mem_storage.h"
#include "protocol/events.h"
#include "protocol/protocol.h"
#include "test_util.h"

struct Host : ProtocolHost {
    std::string active         = "vscode-debug";
    bool        remote_test    = false;
    bool        bootloader     = false;
    int         settings_calls = 0;
    int         profiles_calls = 0;
    bool        activate_profile(const char* id, size_t len) override {
        active.assign(id, len);
        return true;
    }
    void        set_remote_test(bool enabled) override { remote_test = enabled; }
    void        request_bootloader() override { bootloader = true; }
    void        settings_changed() override { ++settings_calls; }
    void        profiles_changed() override { ++profiles_calls; }
    const char* active_profile_id() override { return active.c_str(); }
};

struct Rig {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store{storage, settings};
    Host         host;
    Protocol     proto{store, settings, storage, host};
    Rig() { store.begin(); }
    std::string ask(const std::string& req) {
        static char  out[kMaxLineLen + 1];
        const size_t reply_length = proto.handle_line(req.data(), req.size(), out, sizeof(out));
        return std::string(out, reply_length);
    }
};

static bool has(const std::string& text, const char* part) {
    return text.find(part) != std::string::npos;
}

static std::string profile_json(const char* id) {
    std::string json = std::string(R"({"id":")") + id + R"(","name":"N","keys":[)";
    for (int key_index = 0; key_index < 9; ++key_index)
        json += std::string(key_index ? "," : "") + R"({"label":"x"})";
    return json + "]}";
}

static void info_and_list() {
    Rig               rig;
    const std::string info = rig.ask(R"({"id":1,"cmd":"info"})");
    CHECK(has(info, R"("id":1,"ok":true)"));
    CHECK(has(info, R"("proto":6)"));
    CHECK(has(info, R"("icons":[)"));
    const std::string list = rig.ask(R"({"id":2,"cmd":"list"})");
    CHECK(has(list, R"("id":"vscode-debug")"));
    CHECK(has(list, R"("color":"#E5534B")"));
    CHECK(has(list, R"("icon":"bug")"));
}

static void get_returns_the_stored_profile() {
    Rig               rig;
    const std::string res = rig.ask(R"({"id":3,"cmd":"get","profile":"media"})");
    CHECK(has(res, R"("ok":true)"));
    CHECK(has(res, R"("profile":{"id":"media")"));
    CHECK(has(rig.ask(R"({"id":4,"cmd":"get","profile":"nope"})"), R"("error":"not_found")"));
}

static void put_valid_and_invalid() {
    Rig               rig;
    const std::string ok = rig.ask(R"({"id":5,"cmd":"put","profile":)" + profile_json("mine") + "}");
    CHECK(has(ok, R"("ok":true)"));
    CHECK(rig.store.index_of("mine", 4) >= 0);
    CHECK_EQ(rig.host.profiles_calls, 1);
    CHECK(rig.storage.exists("/settings.json"));  // order persisted

    const std::string bad = rig.ask(R"({"id":6,"cmd":"put","profile":{"id":"x","name":"X","keys":[]}})");
    CHECK(has(bad, R"("ok":false)"));
    CHECK(has(bad, R"("error":"validation")"));
    CHECK(has(bad, R"("path":"keys")"));
}

static void delete_and_order() {
    Rig rig;
    rig.ask(R"({"id":1,"cmd":"put","profile":)" + profile_json("mine") + "}");
    CHECK(has(rig.ask(R"({"id":2,"cmd":"delete","profile":"mine"})"), R"("ok":true)"));
    CHECK(has(rig.ask(R"({"id":3,"cmd":"delete","profile":"mine"})"), "not_found"));

    std::string ids = "[";
    for (int profile_index = rig.store.count() - 1; profile_index >= 0; --profile_index) {
        ids += std::string("\"") + rig.store.meta(static_cast<uint8_t>(profile_index)).id + "\"" +
               (profile_index ? "," : "");
    }
    ids += "]";
    CHECK(has(rig.ask(R"({"id":4,"cmd":"order","ids":)" + ids + "}"), R"("ok":true)"));
    CHECK(has(rig.ask(R"({"id":5,"cmd":"order","ids":["media"]})"), R"("ok":false)"));
}

static void gesture_time_settings() {
    Rig rig;
    CHECK(has(rig.ask(R"({"id":1,"cmd":"get_settings"})"), R"("combo_ms":50)"));
    CHECK(has(rig.ask(R"({"id":1,"cmd":"get_settings"})"), R"("tap_ms":200)"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"set_settings","settings":{"combo_ms":80,"tap_ms":300}})"), R"("ok":true)"));
    CHECK_EQ(rig.settings.combo_ms, 80);
    CHECK_EQ(rig.settings.tap_ms, 300);
    CHECK(has(rig.ask(R"({"id":3,"cmd":"set_settings","settings":{"combo_ms":10}})"), R"("ok":false)"));
    CHECK(has(rig.ask(R"({"id":4,"cmd":"set_settings","settings":{"tap_ms":700}})"), R"("ok":false)"));
    CHECK_EQ(rig.settings.combo_ms, 80);
}

static void release_trigger_and_home_timeout_settings() {
    Rig rig;
    CHECK(has(rig.ask(R"({"id":1,"cmd":"get_settings"})"), R"("home_timeout_s":30)"));
    CHECK(has(rig.ask(R"({"id":1,"cmd":"get_settings"})"), R"("release_trigger":false)"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"set_settings","settings":{"home_timeout_s":45,"release_trigger":true}})"),
              R"("ok":true)"));
    CHECK_EQ(rig.settings.home_timeout_s, 45);
    CHECK(rig.settings.release_trigger);
    CHECK(has(rig.ask(R"({"id":3,"cmd":"set_settings","settings":{"home_timeout_s":4000}})"), R"("ok":false)"));
    CHECK(has(rig.ask(R"({"id":4,"cmd":"set_settings","settings":{"release_trigger":"yes"}})"), R"("ok":false)"));
    CHECK_EQ(rig.settings.home_timeout_s, 45);  // a rejected update changes nothing
}

static void settings_commands() {
    Rig rig;
    CHECK(has(rig.ask(R"({"id":1,"cmd":"get_settings"})"), R"("brightness":80)"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"set_settings","settings":{"os":"mac","brightness":50}})"), R"("ok":true)"));
    CHECK(rig.settings.os == hidkeys::HostOs::Mac);
    CHECK_EQ(rig.settings.brightness, 50);
    CHECK_EQ(rig.host.settings_calls, 1);
    CHECK(has(rig.ask(R"({"id":3,"cmd":"set_settings","settings":{"brightness":1}})"), R"("error":"validation")"));
}

static void activate_test_bootloader_reset() {
    Rig rig;
    CHECK(has(rig.ask(R"({"id":1,"cmd":"activate","profile":"media"})"), R"("ok":true)"));
    CHECK(rig.host.active == "media");
    CHECK(has(rig.ask(R"({"id":2,"cmd":"test","on":true})"), R"("ok":true)"));
    CHECK(rig.host.remote_test);
    CHECK(!rig.host.bootloader);
    CHECK(has(rig.ask(R"({"id":3,"cmd":"bootloader"})"), R"("ok":true)"));
    CHECK(rig.host.bootloader);
    rig.ask(R"({"id":4,"cmd":"put","profile":)" + profile_json("mine") + "}");
    CHECK(has(rig.ask(R"({"id":5,"cmd":"factory_reset"})"), R"("ok":true)"));
    CHECK_EQ(rig.store.index_of("mine", 4), -1);
}

static void malformed_requests() {
    Rig rig;
    CHECK(has(rig.ask("garbage"), R"("error":"bad_request")"));
    CHECK(has(rig.ask(R"({"cmd":"info"})"), "id required"));
    CHECK(has(rig.ask(R"({"id":9})"), "cmd required"));
    CHECK(has(rig.ask(R"({"id":9,"cmd":"zzz"})"), R"("error":"unknown_cmd")"));
    CHECK(has(rig.ask(R"({"id":9,"cmd":"get"})"), "bad_request"));
}

static void events_are_formatted() {
    char      buf[128];
    HostEvent host_event;
    host_event.kind  = HostEvent::Kind::Key;
    host_event.index = 4;
    host_event.down  = true;
    CHECK(format_event(host_event, buf, sizeof(buf)) > 0);
    CHECK(std::string(buf) == R"({"evt":"key","k":5,"state":"down"})");
    host_event.kind = HostEvent::Kind::Encoder;
    host_event.dir  = -1;
    format_event(host_event, buf, sizeof(buf));
    CHECK(std::string(buf) == R"({"evt":"enc","dir":-1})");
    host_event.kind = HostEvent::Kind::ProfileChanged;
    std::strcpy(host_event.id, "media");
    format_event(host_event, buf, sizeof(buf));
    CHECK(std::string(buf) == R"({"evt":"profile","id":"media"})");
}

int main() {
    info_and_list();
    get_returns_the_stored_profile();
    put_valid_and_invalid();
    delete_and_order();
    release_trigger_and_home_timeout_settings();
    gesture_time_settings();
    settings_commands();
    activate_test_bootloader_reset();
    malformed_requests();
    events_are_formatted();
    return test_failures();
}
