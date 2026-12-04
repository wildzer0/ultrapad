// Unit tests for the serial protocol, on an in-memory file system.
#include <cstring>
#include <string>

#include "mem_storage.h"
#include "protocol/events.h"
#include "protocol/protocol.h"
#include "ram_icon_flash.h"
#include "protocol/base64.h"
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
    MemStorage       storage;
    Settings         settings;
    ProfileStore     store{storage, settings};
    Host             host;
    RamFlash         flash;
    icons::IconStore icons{flash};
    Protocol         proto{store, settings, storage, host, &icons};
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
    CHECK(has(info, R"("proto":14)"));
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

// proto 11: there is one Home. The old "home" setting is no longer reported; a client that still sends it is not an error.
static void home_style_is_gone() {
    Rig rig;
    CHECK(!has(rig.ask(R"({"id":1,"cmd":"get_settings"})"), R"("home":)"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"set_settings","settings":{"home":"map"}})"), R"("ok":true)"));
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

// How long messages stay on the display: one setting for all of them (300..10000 ms, default 2000).
static void message_duration_setting() {
    Rig rig;
    CHECK(has(rig.ask(R"({"id":1,"cmd":"get_settings"})"), R"("message_ms":2000)"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"set_settings","settings":{"message_ms":500}})"), R"("ok":true)"));
    CHECK_EQ(rig.settings.message_ms, 500);
    CHECK(has(rig.ask(R"({"id":3,"cmd":"set_settings","settings":{"message_ms":100}})"), R"("error":"validation")"));
    CHECK(has(rig.ask(R"({"id":4,"cmd":"set_settings","settings":{"message_ms":20000}})"), R"("error":"validation")"));
    CHECK_EQ(rig.settings.message_ms, 500);
}

static void settings_commands() {
    Rig rig;
    CHECK(has(rig.ask(R"({"id":1,"cmd":"get_settings"})"), R"("off_s":120)"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"set_settings","settings":{"os":"mac","off_s":50}})"), R"("ok":true)"));
    CHECK(rig.settings.os == hidkeys::HostOs::Mac);
    CHECK_EQ(rig.settings.off_s, 50);
    CHECK_EQ(rig.host.settings_calls, 1);
    CHECK(has(rig.ask(R"({"id":3,"cmd":"set_settings","settings":{"off_s":99999}})"), R"("error":"validation")"));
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

static void screensaver_and_timer_colour_settings() {
    Rig               rig;
    const std::string got = rig.ask(R"({"id":1,"cmd":"get_settings"})");
    CHECK(has(got, R"("standby":"logo")"));
    CHECK(has(got, R"("standby_text":"ULTRAPAD")"));
    CHECK(has(got, R"("standby_icon":"")"));
    CHECK(has(got, R"("standby_color":"#FFFFFF")"));
    CHECK(has(got, R"("standby_level":15)"));
    CHECK(has(got, R"("timer_work":"")"));
    CHECK(has(got, R"("timer_rest":"#2EB67D")"));
    CHECK(has(got, R"("timer_done":"#E5484D")"));
    CHECK(has(
        rig.ask(
            R"({"id":2,"cmd":"set_settings","settings":{"standby":"text","standby_text":"Hi there","standby_icon":"custom:logo","standby_color":"#00ff80","standby_level":40,"timer_work":"#123456","timer_rest":""}})"),
        R"("ok":true)"));
    CHECK_EQ(rig.settings.standby_style, 2);
    CHECK(std::strcmp(rig.settings.standby_text, "Hi there") == 0);
    CHECK_EQ(rig.settings.standby_icon, kIconCustom);
    CHECK(std::strcmp(rig.settings.standby_icon_id, "logo") == 0);
    CHECK_EQ(rig.settings.standby_color, 0x00FF80u);
    CHECK_EQ(rig.settings.standby_level, 40);
    CHECK_EQ(rig.settings.timer_work, 0x123456u);
    CHECK_EQ(rig.settings.timer_rest, 0u);
    const std::string back = rig.ask(R"({"id":3,"cmd":"get_settings"})");
    CHECK(has(back, R"("standby_icon":"custom:logo")"));
    CHECK(has(back, R"("standby_color":"#00FF80")"));
    CHECK(has(back, R"("timer_rest":"")"));
    CHECK(has(rig.ask(R"({"id":4,"cmd":"set_settings","settings":{"standby_icon":""}})"), R"("ok":true)"));
    CHECK_EQ(rig.settings.standby_icon, kIconNone);
    // rejected values leave everything as it was
    for (const char* bad :
         {R"("standby":"disco")", R"("standby_text":"thirteen chars")", R"("standby_text":"a\"b")",
          R"("standby_icon":"nope")", R"("standby_icon":"custom:BAD")", R"("standby_color":"red")",
          R"("standby_level":4)", R"("standby_level":61)", R"("timer_done":"#000000")", R"("timer_work":"blue")"}) {
        const std::string reply = rig.ask(std::string(R"({"id":9,"cmd":"set_settings","settings":{)") + bad + "}}");
        CHECK(has(reply, R"("ok":false)"));
    }
    CHECK_EQ(rig.settings.standby_style, 2);
    CHECK_EQ(rig.settings.timer_work, 0x123456u);
}

static void custom_timer_settings() {
    Rig rig;
    CHECK(has(rig.ask(R"({"id":1,"cmd":"get_settings"})"), R"("timer_presets":[])"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"set_settings","settings":{"timer_presets":[240,90,43200]}})"), R"("ok":true)"));
    CHECK_EQ(rig.settings.ntimer_presets, 3);
    CHECK_EQ(rig.settings.timer_presets[0], 240u);
    CHECK_EQ(rig.settings.timer_presets[2], 43200u);
    CHECK(has(rig.ask(R"({"id":3,"cmd":"get_settings"})"), R"("timer_presets":[240,90,43200])"));
    CHECK(has(rig.ask(R"({"id":4,"cmd":"set_settings","settings":{"timer_presets":[]}})"), R"("ok":true)"));
    CHECK_EQ(rig.settings.ntimer_presets, 0);
    rig.ask(R"({"id":5,"cmd":"set_settings","settings":{"timer_presets":[100]}})");
    for (const char* bad :
         {R"("timer_presets":[4])", R"("timer_presets":[43201])", R"("timer_presets":[1,2,3,4,5,6,7])",
          R"("timer_presets":"240")", R"("timer_presets":["a"])", R"("timer_presets":[10.5])"}) {
        CHECK(has(rig.ask(std::string(R"({"id":9,"cmd":"set_settings","settings":{)") + bad + "}}"), R"("ok":false)"));
    }
    CHECK_EQ(rig.settings.ntimer_presets, 1);  // rejected values changed nothing
    CHECK_EQ(rig.settings.timer_presets[0], 100u);
}

// The settings file must hold the worst case (16 long profile ids, every text at its longest) and read back the same.
static void settings_file_worst_case_round_trips() {
    Settings settings;
    settings.norder = 16;
    for (int index = 0; index < 16; ++index)
        std::snprintf(settings.order[index], sizeof(settings.order[index]), "profile-with-long-id-%02d", index);
    std::strcpy(settings.active, settings.order[15]);
    std::strcpy(settings.standby_text, "123456789012");
    settings.standby_icon = kIconCustom;
    std::strcpy(settings.standby_icon_id, "twelve_chars");
    settings.timer_work     = 0x112233;
    settings.ntimer_presets = 6;
    for (int index = 0; index < 6; ++index)
        settings.timer_presets[index] = 43200 - index;
    static char json[1536];
    const int   length = settings_to_json(settings, json, sizeof(json));
    CHECK(length > 0);
    CHECK(length < 1400);  // room to spare in the 1536-byte buffers of settings_load / settings_save
    Settings back;
    CHECK(settings_apply_json(&back, json, static_cast<size_t>(length), true, nullptr, 0));
    CHECK_EQ(back.norder, 16);
    CHECK(std::strcmp(back.order[15], "profile-with-long-id-15") == 0);
    CHECK(std::strcmp(back.standby_text, "123456789012") == 0);
    CHECK(std::strcmp(back.standby_icon_id, "twelve_chars") == 0);
    CHECK_EQ(back.timer_work, 0x112233u);
    CHECK_EQ(back.ntimer_presets, 6);
    CHECK_EQ(back.timer_presets[5], 43195u);
}

// ---- icons ---------------------------------------------------------------------------------------------------

static std::string b64(const std::vector<uint8_t>& bytes) {
    char         text[9000];
    const size_t length = base64::encode(bytes.data(), bytes.size(), text, sizeof(text));
    return std::string(text, length);
}

static std::vector<uint8_t> ramp(size_t count, uint8_t seed) {
    std::vector<uint8_t> out(count);
    for (size_t index = 0; index < count; ++index)
        out[index] = static_cast<uint8_t>(seed + index * 5);
    return out;
}

static std::string put_chunk(Rig& rig, int id, const char* icon, const char* format, int dim, size_t offset,
                             const std::vector<uint8_t>& chunk, bool last) {
    return rig.ask("{\"id\":" + std::to_string(id) + ",\"cmd\":\"icon_put\",\"icon\":\"" + icon + "\",\"format\":\"" +
                   format + "\",\"w\":" + std::to_string(dim) + ",\"h\":" + std::to_string(dim) +
                   ",\"offset\":" + std::to_string(offset) + ",\"data\":\"" + b64(chunk) +
                   "\",\"last\":" + (last ? "true" : "false") + "}");
}

static void icons_upload_in_chunks_and_read_back() {
    Rig                        rig;
    const auto                 pixels = ramp(48 * 48 * 3, 7);  // a Color icon: 6912 bytes in three chunks
    const std::vector<uint8_t> first(pixels.begin(), pixels.begin() + 2304);
    const std::vector<uint8_t> second(pixels.begin() + 2304, pixels.begin() + 4608);
    const std::vector<uint8_t> third(pixels.begin() + 4608, pixels.end());
    CHECK(has(put_chunk(rig, 1, "pic", "color", 48, 0, first, false), R"("ok":true)"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"icon_list"})"), R"("icons":[])"));  // not committed yet
    CHECK(has(put_chunk(rig, 3, "pic", "color", 48, 2304, second, false), R"("ok":true)"));
    CHECK(has(put_chunk(rig, 4, "pic", "color", 48, 4608, third, true), R"("ok":true)"));
    const std::string list = rig.ask(R"({"id":5,"cmd":"icon_list"})");
    CHECK(has(list, R"("id":"pic","format":"color","w":48,"h":48)"));
    CHECK(has(list, R"("max":32)"));

    // read it back in chunks and compare
    std::vector<uint8_t> back;
    for (size_t offset = 0; offset < pixels.size(); offset += 2048) {
        const std::string reply = rig.ask(
            "{\"id\":6,\"cmd\":\"icon_get\",\"icon\":\"pic\",\"offset\":" + std::to_string(offset) + ",\"len\":2048}");
        CHECK(has(reply, R"("total":6912)"));
        const size_t start = reply.find("\"data\":\"") + 8;
        const size_t end   = reply.find('"', start);
        uint8_t      chunk[2048];
        const int    got = base64::decode(reply.data() + start, end - start, chunk, sizeof(chunk));
        CHECK(got > 0);
        back.insert(back.end(), chunk, chunk + got);
    }
    CHECK(back == pixels);
}

static void icon_in_a_single_message_and_delete() {
    Rig        rig;
    const auto pixels = ramp(24 * 24, 3);
    CHECK(has(put_chunk(rig, 1, "tiny", "mask", 24, 0, pixels, true), R"("ok":true)"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"icon_list"})"), R"("id":"tiny")"));
    CHECK(has(rig.ask(R"({"id":3,"cmd":"icon_delete","icon":"tiny"})"), R"("ok":true)"));
    CHECK(has(rig.ask(R"({"id":4,"cmd":"icon_delete","icon":"tiny"})"), R"("error":"not_found")"));
    CHECK(has(rig.ask(R"({"id":5,"cmd":"icon_get","icon":"tiny"})"), R"("error":"not_found")"));
}

static void icon_errors() {
    Rig        rig;
    const auto pixels = ramp(24 * 24, 3);
    CHECK(has(rig.ask(R"({"id":1,"cmd":"icon_put"})"), R"("error":"bad_request")"));
    CHECK(has(put_chunk(rig, 2, "BAD", "mask", 24, 0, pixels, true), R"("error":"bad_request")"));
    CHECK(has(put_chunk(rig, 3, "ok", "gif", 24, 0, pixels, true), R"("error":"validation")"));
    CHECK(has(put_chunk(rig, 4, "ok", "mask", 49, 0, pixels, true), R"("error":"validation")"));
    // too short for the declared size
    CHECK(has(put_chunk(rig, 5, "ok", "mask", 24, 0, ramp(100, 1), true), R"("error":"validation")"));
    // a chunk that does not continue the upload
    CHECK(has(put_chunk(rig, 6, "ok", "mask", 24, 0, ramp(300, 1), false), R"("ok":true)"));
    CHECK(has(put_chunk(rig, 7, "ok", "mask", 24, 999, ramp(10, 1), false), R"("error":"validation")"));
    // data longer than the icon
    CHECK(has(put_chunk(rig, 8, "ok", "mask", 8, 0, ramp(100, 1), true), R"("error":"validation")"));
    // not base64
    CHECK(has(rig.ask(R"({"id":9,"cmd":"icon_put","icon":"ok","format":"mask","w":8,"h":8,"data":"!!!!"})"),
              R"("error":"validation")"));
    CHECK(has(rig.ask(R"({"id":10,"cmd":"icon_get","icon":"ok","len":99999})"), R"("error")"));
    CHECK(has(rig.ask(R"({"id":11,"cmd":"icon_nope","icon":"ok"})"), R"("error":"unknown_cmd")"));
}

static void icons_unavailable_without_a_store() {
    MemStorage   storage;
    Settings     settings;
    ProfileStore store{storage, settings};
    Host         host;
    Protocol     proto{store, settings, storage, host};
    store.begin();
    static char  out[kMaxLineLen + 1];
    const char   request[] = R"({"id":1,"cmd":"icon_list"})";
    const size_t length    = proto.handle_line(request, sizeof(request) - 1, out, sizeof(out));
    CHECK(has(std::string(out, length), R"("error":"failed")"));
}

static void list_names_custom_icons() {
    Rig               rig;
    const std::string profile =
        R"({"id":"cust","name":"C","icon":"custom:logo","keys":[{"label":"a"},{"label":"b"},{"label":"c"},{"label":"d"},{"label":"e"},{"label":"f"},{"label":"g"},{"label":"h"},{"label":"i"}]})";
    CHECK(has(rig.ask(R"({"id":1,"cmd":"put","profile":)" + profile + "}"), R"("ok":true)"));
    CHECK(has(rig.ask(R"({"id":2,"cmd":"list"})"), R"("icon":"custom:logo")"));
}

int main() {
    info_and_list();
    get_returns_the_stored_profile();
    put_valid_and_invalid();
    delete_and_order();
    release_trigger_and_home_timeout_settings();
    home_style_is_gone();
    gesture_time_settings();
    screensaver_and_timer_colour_settings();
    custom_timer_settings();
    settings_file_worst_case_round_trips();
    settings_commands();
    message_duration_setting();
    activate_test_bootloader_reset();
    malformed_requests();
    events_are_formatted();
    icons_upload_in_chunks_and_read_back();
    icon_in_a_single_message_and_delete();
    icon_errors();
    icons_unavailable_without_a_store();
    list_names_custom_icons();
    return test_failures();
}
