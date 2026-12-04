// End-to-end tests of App (gestures + executor + profiles + UI state) without hardware.
#include <cstring>
#include <string>
#include <vector>

#include "app/app.h"
#include "mem_storage.h"
#include "storage/defaults.h"
#include "ram_icon_flash.h"
#include "test_util.h"

struct Sink : HidSink {
    struct Kb {
        uint8_t mods;
        uint8_t first_key;
    };
    std::vector<Kb>       kb;
    std::vector<uint16_t> consumer_log;
    void                  keyboard(uint8_t mods, const uint8_t keys[6]) override { kb.push_back({mods, keys[0]}); }
    void                  consumer(uint16_t usage) override { consumer_log.push_back(usage); }
    void                  mouse(uint8_t, int8_t, int8_t) override {}
    size_t                presses() const {
        size_t pressed_count = 0;
        for (const auto& report : kb)
            pressed_count += report.first_key != 0;
        return pressed_count;
    }
};

struct Sim {
    MemStorage       storage;
    Sink             sink;
    RamFlash         icon_flash;
    icons::IconStore icon_store{icon_flash};
    App              app;
    uint32_t         now_ms = 1000;

    explicit Sim(const char* active = "vscode-debug", const char* settings_extra = "",
                 const char* profile_json = nullptr, bool second_profile = false)
        : app(storage, sink, &icon_store) {
        // The trigger is a profile field (proto 15): tests ask for it with "release_trigger":true in settings_extra,
        // which here becomes "trigger":"release" in the profile (the default profile of that id when none is given).
        std::string json         = profile_json ? profile_json : "";
        const bool  want_release = std::string(settings_extra).find("\"release_trigger\":true") != std::string::npos;
        if (json.empty() && want_release) {
            for (unsigned index = 0; index < kDefaultProfileCount; ++index) {
                const std::string candidate(kDefaultProfiles[index].json, kDefaultProfiles[index].len);
                if (candidate.find(std::string("\"id\":\"") + active + "\"") != std::string::npos) json = candidate;
            }
        }
        if (want_release && !json.empty()) json.insert(json.find('{') + 1, "\"trigger\":\"release\",");
        if (!json.empty()) storage.files[std::string("/profiles/") + active + ".json"] = json;
        if (second_profile)  // a second profile next to the given one (the default ones are only seeded into an empty store)
            storage.files["/profiles/zz-second.json"] =
                R"({"id":"zz-second","name":"Second","keys":[{"label":"a"},{"label":"b"},{"label":"c"},{"label":"d"},{"label":"e"},{"label":"f"},{"label":"g"},{"label":"h"},{"label":"i"}]})";
        storage.files["/settings.json"] = std::string(R"({"active":")") + active + "\"" + settings_extra + "}";
        app.init(now_ms);
    }
    void adv(uint32_t duration_ms) {
        for (uint32_t tick = 0; tick < duration_ms; ++tick)
            app.tick(++now_ms);
    }
    void key(uint8_t key_index, uint32_t hold_ms = 50) {
        app.on_key(key_index, true, now_ms);
        adv(hold_ms);
        app.on_key(key_index, false, now_ms);
        adv(30);
    }
    void click() {
        app.on_encoder_button(true, now_ms);
        adv(50);
        app.on_encoder_button(false, now_ms);
        adv(10);
    }
    void long_press() {
        app.on_encoder_button(true, now_ms);
        adv(650);
        app.on_encoder_button(false, now_ms);
        adv(10);
    }
    void rotate(int8_t direction) {
        app.on_encoder_rotate(direction, now_ms);
        adv(5);
    }
    // From Home: press + turn to the last position of the profile selector (the menu), release.
    void open_menu() {
        app.on_encoder_button(true, now_ms);
        adv(100);
        for (int step = 0; step < 32; ++step) {
            rotate(+1);
            const UiSnapshot snapshot = snap();
            if (snapshot.screen == Screen::Selector && snapshot.sel_index == snapshot.sel_count) break;
        }
        app.on_encoder_button(false, now_ms);
        adv(60);
    }
    UiSnapshot snap() {
        UiSnapshot snapshot;
        app.read_snapshot(&snapshot);
        return snapshot;
    }
};

static UiSnapshot g_s;  // keep large structs off the stack

static void boot_state() {
    Sim sim;
    CHECK(std::strcmp(sim.app.active_profile().id, "vscode-debug") == 0);
    g_s = sim.snap();
    CHECK(g_s.screen == Screen::Home);
    CHECK(std::strcmp(g_s.name, "VS Debug") == 0);
    CHECK(g_s.power == Power::Active);
}

static void key_sends_hid_and_releases() {
    Sim sim;
    sim.app.on_key(0, true, sim.now_ms);
    CHECK_EQ(sim.sink.kb.size(), 1u);
    CHECK_EQ(sim.sink.kb[0].first_key, 0x3E);  // F5
    sim.adv(100);
    sim.app.on_key(0, false, sim.now_ms);
    CHECK_EQ(sim.sink.kb.back().first_key, 0);
}

static void key_with_hold_tap_and_hold() {
    Sim sim;          // K5 "Stop": tap SHIFT+F5, hold PRIMARY+SHIFT+F5
    sim.key(4, 100);  // quick tap
    CHECK_EQ(sim.sink.presses(), 1u);
    CHECK_EQ(sim.sink.kb[0].mods, hidkeys::kModShift);

    Sim other_sim;
    other_sim.app.on_key(4, true, other_sim.now_ms);
    other_sim.adv(450);
    CHECK_EQ(other_sim.sink.presses(), 1u);
    CHECK_EQ(other_sim.sink.kb[0].mods, hidkeys::kModCtrl | hidkeys::kModShift);  // PRIMARY -> CTRL on win
    other_sim.app.on_key(4, false, other_sim.now_ms);
    CHECK_EQ(other_sim.sink.kb.back().first_key, 0);
}

static void encoder_rotation_and_click_send_pulses() {
    Sim sim;
    sim.rotate(+1);
    sim.adv(50);
    CHECK_EQ(sim.sink.presses(), 1u);
    CHECK_EQ(sim.sink.kb[0].first_key, 0x43);   // F10
    CHECK_EQ(sim.sink.kb.back().first_key, 0);  // released by the pulse
    sim.click();
    sim.adv(50);
    CHECK_EQ(sim.sink.presses(), 2u);  // F11
}

// A profile whose K9 has an Fn action "next profile" (the default profiles have no Fn actions since the selector).
static const char* kFnProfile = R"({"id":"vscode-debug","name":"FnProf","keys":[
  {"label":"a"},{"label":"b"},{"label":"c"},{"label":"d"},{"label":"e"},{"label":"f"},{"label":"g"},{"label":"h"},
  {"label":"Nine","fn":{"type":"profile","target":"next"}}]})";

static void fn_layer_switches_profile() {
    Sim       sim("vscode-debug", "", kFnProfile, true);
    const int start = sim.app.active_index();
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(20);
    sim.app.on_key(8, true, sim.now_ms);  // K9 fn = next profile
    sim.adv(20);
    sim.app.on_key(8, false, sim.now_ms);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(50);
    CHECK(sim.app.active_index() != start);  // moved on to the next profile
    CHECK_EQ(sim.sink.presses(), 0u);
    CHECK(std::strcmp(sim.app.settings().active, sim.app.active_profile().id) == 0);
}

static void selector_changes_profile_on_release() {
    Sim sim;
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(20);
    sim.rotate(-1);
    CHECK(sim.snap().screen == Screen::Selector);
    CHECK_EQ(sim.snap().sel_count, kDefaultProfileCount);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(20);
    g_s = sim.snap();
    CHECK(g_s.screen == Screen::Home);
    CHECK(std::strcmp(sim.app.active_profile().id, "vscode-debug") != 0);
    CHECK_EQ(sim.sink.presses(), 0u);
}

static void no_display_long_press_opens_no_menu() {
    Sim sim;
    sim.app.set_display_present(false);
    sim.long_press();
    CHECK(sim.snap().screen == Screen::Home);  // no hidden menu
    // ...but the profile selector still works and exposes its state for the LED
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(20);
    sim.rotate(+1);
    CHECK(sim.app.selector_open());
    CHECK(sim.app.selector_index() != sim.app.active_index());
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(20);
    CHECK(!sim.app.selector_open());
}

static void menu_test_screen_sends_nothing() {
    Sim sim;
    sim.open_menu();
    CHECK(sim.snap().screen == Screen::Menu);
    sim.click();  // Test is the first entry
    CHECK(sim.snap().screen == Screen::Test);
    sim.key(2);  // K3 "Into"
    g_s = sim.snap();
    CHECK(std::strstr(g_s.test_line1, "K3") != nullptr);
    CHECK(std::strcmp(g_s.test_line2, "F11") == 0);
    CHECK_EQ(sim.sink.presses(), 0u);  // nothing reached the PC
    sim.long_press();                  // back to the menu
    CHECK(sim.snap().screen == Screen::Menu);
    sim.long_press();
    CHECK(sim.snap().screen == Screen::Home);
}

static void settings_edit_changes_os_and_primary() {
    Sim sim;
    sim.open_menu();
    sim.rotate(+1);
    sim.rotate(+1);  // Settings
    sim.click();
    CHECK(sim.snap().screen == Screen::Settings);
    sim.click();     // edit row 0 (OS)
    sim.rotate(+1);  // win -> mac
    CHECK(sim.app.settings().os == hidkeys::HostOs::Mac);
    sim.click();  // stop editing
    sim.long_press();
    sim.long_press();  // back to Home
    CHECK(sim.snap().screen == Screen::Home);
    sim.key(6);  // K7 "Palette" PRIMARY+SHIFT+P -> GUI on mac
    CHECK_EQ(sim.sink.kb[0].mods, hidkeys::kModGui | hidkeys::kModShift);
    sim.adv(2500);  // settings are saved after 2 s
    CHECK(sim.storage.files["/settings.json"].find("\"os\":\"mac\"") != std::string::npos);
}

static void update_firmware_needs_two_clicks() {
    Sim sim;
    sim.open_menu();
    sim.rotate(+1);
    sim.rotate(+1);
    sim.click();  // Settings
    uint8_t row = 0;
    for (int step = 0; step < kSettingsRows && std::strncmp(sim.snap().settings_text[row], "Update", 6) != 0; ++step) {
        sim.rotate(+1);  // move to the "Update FW" row
        row = sim.snap().settings_row;
    }
    CHECK(std::strncmp(sim.snap().settings_text[row], "Update", 6) == 0);
    sim.click();
    CHECK(!sim.app.bootloader_requested());
    CHECK(std::strstr(sim.snap().settings_text[row], "Sure") != nullptr);
    sim.click();
    CHECK(sim.app.bootloader_requested());
}

// The web app can change the timings and the rotation direction: they apply at once.
static void gesture_timings_and_encoder_invert_come_from_settings() {
    Sim sim;
    CHECK(sim.app.encoder_invert());  // default = cfg::kEncoderInvert
    const char* request =
        R"({"id":1,"cmd":"set_settings","settings":{"long_press_ms":300,"hold_ms":150,"enc_invert":false}})";
    char         out[256];
    const size_t length = sim.app.protocol().handle_line(request, std::strlen(request), out, sizeof(out));
    CHECK(std::string(out, length).find("\"ok\":true") != std::string::npos);
    CHECK(!sim.app.encoder_invert());
    CHECK_EQ(sim.app.settings().long_press_ms, 300);
    // On Home the hold time is the peek time (0.5 s), not this setting: a 350 ms press is still a click.
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(350);
    CHECK(!sim.snap().map_peek);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(10);
    CHECK(sim.snap().screen == Screen::Home);  // never the menu
    // In the menus the setting is the "back" time: 350 ms is now enough.
    sim.open_menu();
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(350);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(10);
    CHECK(sim.snap().screen == Screen::Home);
}

static void remote_test_blocks_hid_but_reports_events() {
    Sim sim;
    sim.app.set_host_connected(true);
    sim.app.set_remote_test(true);
    sim.key(0);
    CHECK_EQ(sim.sink.presses(), 0u);
    HostEvent host_event;
    CHECK(sim.app.pop_event(&host_event));
    CHECK(host_event.kind == HostEvent::Kind::Key && host_event.index == 0 && host_event.down);
    CHECK(sim.app.pop_event(&host_event));
    CHECK(!host_event.down);
    sim.app.set_remote_test(false);
    sim.key(0);
    CHECK(sim.sink.presses() >= 1u);
}

static void no_events_without_host() {
    Sim sim;
    sim.key(0);
    HostEvent host_event;
    CHECK(!sim.app.pop_event(&host_event));
}

static void power_states() {
    Sim sim;
    sim.adv(119000);
    CHECK(sim.snap().power == Power::Active);
    sim.adv(2000);
    CHECK(sim.snap().power == Power::Off);
    sim.key(0);  // any input wakes up and the action still runs
    CHECK(sim.snap().power == Power::Active);
    CHECK(sim.sink.presses() >= 1u);
    sim.app.set_usb_suspended(true);
    sim.adv(5);
    CHECK(sim.snap().power == Power::Off);
}

static void deleting_active_profile_falls_back() {
    Sim          sim;
    char         out[kMaxLineLen + 1];
    const char*  req          = R"({"id":1,"cmd":"delete","profile":"vscode-debug"})";
    const size_t reply_length = sim.app.protocol().handle_line(req, std::strlen(req), out, sizeof(out));
    CHECK(std::string(out, reply_length).find("\"ok\":true") != std::string::npos);
    sim.adv(5);
    CHECK(std::strcmp(sim.app.active_profile().id, "vscode-debug") != 0);
    CHECK(sim.app.active_profile().id[0] != '\0');
}

static void put_active_profile_reloads_it() {
    Sim         sim;
    std::string profile_json = R"({"id":"vscode-debug","name":"Renamed","keys":[)";
    for (int key_index = 0; key_index < 9; ++key_index)
        profile_json += std::string(key_index ? "," : "") + R"({"label":"x"})";
    profile_json += "]}";
    const std::string req = R"({"id":1,"cmd":"put","profile":)" + profile_json + "}";
    char              out[kMaxLineLen + 1];
    sim.app.protocol().handle_line(req.data(), req.size(), out, sizeof(out));
    sim.adv(5);
    CHECK(std::strcmp(sim.app.active_profile().name, "Renamed") == 0);
}

static void text_macro_defers_profile_switch() {
    // A seq that types and then switches profile must finish typing before switching.
    Sim         sim("editing");
    std::string profile_json = R"({"id":"editing","name":"E","keys":[{"label":"m","tap":{"type":"seq","steps":[
      {"type":"text","text":"ab"},{"type":"profile","target":"next"}]}})";
    for (int key_index = 1; key_index < 9; ++key_index)
        profile_json += R"(,{"label":"x"})";
    profile_json += "]}";
    const std::string req = R"({"id":1,"cmd":"put","profile":)" + profile_json + "}";
    char              out[kMaxLineLen + 1];
    sim.app.protocol().handle_line(req.data(), req.size(), out, sizeof(out));
    sim.adv(5);
    sim.key(0, 10);
    sim.adv(300);
    CHECK_EQ(sim.sink.presses(), 2u);  // 'a' and 'b'
    CHECK(std::strcmp(sim.app.active_profile().id, "editing") != 0);
}

// Trigger at release: the key only shows a preview while it is down and fires when it is released.
static void release_trigger_fires_at_release() {
    Sim sim("vscode-debug", R"(,"release_trigger":true)");
    sim.app.on_key(2, true, sim.now_ms);  // K3 "Into" = F11
    sim.adv(100);
    g_s = sim.snap();
    CHECK_EQ(g_s.preview, 1);
    CHECK(std::strstr(g_s.preview_line1, "Into") != nullptr);
    CHECK(std::strcmp(g_s.preview_line2, "F11") == 0);
    CHECK_EQ(sim.sink.presses(), 0u);  // nothing sent while the key is held
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(60);
    CHECK_EQ(sim.sink.presses(), 1u);
    CHECK_EQ(sim.snap().preview, 0);
    CHECK_EQ(sim.app.stats().key_presses[2], 1u);
}

// Turning the knob while a key is held cancels it: nothing is sent, not even by the knob itself.
static void release_trigger_can_be_cancelled_with_the_knob() {
    Sim sim("vscode-debug", R"(,"release_trigger":true)");
    sim.app.on_key(2, true, sim.now_ms);
    sim.adv(100);
    sim.rotate(+1);
    CHECK_EQ(sim.snap().preview, 2);
    CHECK(std::strcmp(sim.snap().preview_line1, "Cancelled") == 0);
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(100);
    CHECK_EQ(sim.sink.presses(), 0u);
    CHECK_EQ(sim.snap().preview, 0);
    sim.key(2);  // the next press works again
    CHECK_EQ(sim.sink.presses(), 1u);
}

// A key with a `hold` action previews the tap, then the hold, and fires the one it ends up being.
static void release_trigger_with_hold_action() {
    Sim sim("vscode-debug", R"(,"release_trigger":true)");
    int hold_key = -1;
    for (int key_index = 0; key_index < cfg::kKeyCount; ++key_index)
        if (sim.app.active_profile().keys[key_index].hold.type != ActionType::None) hold_key = key_index;
    CHECK(hold_key >= 0);
    if (hold_key < 0) return;
    sim.app.on_key(static_cast<uint8_t>(hold_key), true, sim.now_ms);
    sim.adv(100);
    CHECK_EQ(sim.snap().preview, 1);
    CHECK(std::strstr(sim.snap().preview_line1, "(hold)") == nullptr);  // still a tap
    sim.adv(500);
    CHECK(std::strstr(sim.snap().preview_line1, "(hold)") != nullptr);  // now a hold
    CHECK_EQ(sim.sink.presses(), 0u);
    sim.app.on_key(static_cast<uint8_t>(hold_key), false, sim.now_ms);
    sim.adv(60);
    CHECK_EQ(sim.sink.presses(), 1u);
}

// The map used as Home (home style "map"): keys work as on any Home, a held key lights up and stays lit a moment.
static void map_as_home_lights_the_keys() {
    Sim sim("vscode-debug", "");
    CHECK(sim.snap().screen == Screen::Home);
    CHECK(std::strcmp(sim.snap().map_labels[0], "Continue") == 0);  // the map data is filled on Home too
    CHECK_EQ(sim.snap().map_state[2], kKeyIdle);
    sim.app.on_key(2, true, sim.now_ms);  // K3 "Into" = F11
    sim.adv(20);
    g_s = sim.snap();
    CHECK_EQ(g_s.map_state[2], kKeyLit);
    CHECK_EQ(g_s.map_state[0], kKeyIdle);
    CHECK_EQ(sim.sink.presses(), 1u);  // it is the normal Home: the key runs
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(100);
    CHECK_EQ(sim.snap().map_state[2], kKeyLit);  // still lit just after the release: a tap must be visible
    sim.adv(300);
    CHECK_EQ(sim.snap().map_state[2], kKeyIdle);
}

// With "trigger at release" a held key is only armed (nothing sent); the knob cancels it; the release runs it.
static void map_as_home_with_release_trigger() {
    Sim sim("vscode-debug", R"(,"release_trigger":true)");
    sim.app.on_key(2, true, sim.now_ms);
    sim.adv(100);
    CHECK_EQ(sim.snap().map_state[2], kKeyArmed);
    CHECK_EQ(sim.sink.presses(), 0u);
    sim.rotate(+1);
    CHECK_EQ(sim.snap().map_state[2], kKeyCancelled);
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(500);
    CHECK_EQ(sim.snap().map_state[2], kKeyIdle);
    CHECK_EQ(sim.sink.presses(), 0u);  // cancelled: nothing was sent
    sim.app.on_key(2, true, sim.now_ms);
    sim.adv(100);
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(60);
    CHECK_EQ(sim.sink.presses(), 1u);            // not cancelled: sent at release...
    CHECK_EQ(sim.snap().map_state[2], kKeyLit);  // ...and lit for a moment
    sim.adv(400);
    CHECK_EQ(sim.snap().map_state[2], kKeyIdle);
}

// On the map used as Home the long press of the knob does not open the menu: the Fn layer stays as long as it is held,
// a key then runs its Fn action; the menu opens with press + rotate. Other styles keep the long press for the menu.
static void map_as_home_long_hold_keeps_the_fn_layer() {
    Sim sim("vscode-debug", "");
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(2000);  // far longer than the long press
    g_s = sim.snap();
    CHECK(g_s.screen == Screen::Home);  // no menu
    CHECK(g_s.map_peek);                // the plain map first...
    CHECK_EQ(g_s.peek_key, 0);
    sim.app.on_key(8, true, sim.now_ms);  // K9
    sim.adv(60);
    CHECK_EQ(sim.snap().peek_key, 9);  // ...and the detail of the key once it is pressed
    sim.app.on_key(8, false, sim.now_ms);
    sim.adv(60);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(60);
    CHECK(sim.snap().screen == Screen::Home);
    CHECK(!sim.snap().map_peek);
    CHECK_EQ(sim.snap().peek_key, 0);

    Sim quick("vscode-debug", "");  // a quick click is still a click (no menu, no Fn layer)
    quick.click();
    CHECK(quick.snap().screen == Screen::Home);

    Sim other;  // every style is the same: the long press shows the peek (the map) and never opens the menu
    other.app.on_encoder_button(true, other.now_ms);
    other.adv(2000);
    CHECK(other.snap().screen == Screen::Home);
    CHECK(other.snap().map_peek);
    other.app.on_encoder_button(false, other.now_ms);
    other.adv(60);
    CHECK(other.snap().screen == Screen::Home);
    CHECK(!other.snap().map_peek);
}

// Press + turn is the one way to navigate, on every Home style: the ring holds the profiles and, last, the menu.
static void press_and_turn_selects_a_profile_or_the_menu() {
    for (const char* extra : {"", "", R"(,"home":"name")"}) {
        Sim       sim("vscode-debug", extra);
        const int start = sim.app.active_index();
        sim.app.on_encoder_button(true, sim.now_ms);
        sim.adv(100);
        sim.rotate(+1);
        g_s = sim.snap();
        CHECK(g_s.screen == Screen::Selector);
        CHECK(g_s.sel_menu_entry);
        CHECK_EQ(g_s.sel_index, (start + 1) % g_s.sel_count);
        sim.app.on_encoder_button(false, sim.now_ms);  // release on the next profile: it is activated
        sim.adv(60);
        CHECK(sim.snap().screen == Screen::Home);
        CHECK_EQ(sim.app.active_index(), (start + 1) % sim.snap().sel_count);
    }
    Sim sim;
    sim.open_menu();  // the last position, after the profiles
    CHECK(sim.snap().screen == Screen::Menu);
    CHECK_EQ(sim.snap().menu_index, 0);
    sim.long_press();  // a long press still leaves the menu
    CHECK(sim.snap().screen == Screen::Home);
}

// The menu has no Profiles or Map entry any more (the selector and the peek do that): it opens on Test.
static void the_menu_has_no_profiles_entry() {
    Sim sim;
    // Home knows which profile is active and how many there are (the page dots).
    CHECK(sim.snap().profile_count >= 5);
    CHECK_EQ(sim.snap().profile_index, sim.app.active_index());
    sim.open_menu();
    CHECK_EQ(sim.snap().menu_index, 0);  // Test
    sim.click();
    CHECK(sim.snap().screen == Screen::Test);
}

// Holding the knob shows the Fn layer on the map used as Home (not on a quick click); on other styles nothing changes.
static void map_as_home_shows_the_fn_layer_while_the_knob_is_held() {
    Sim sim("vscode-debug", "");
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(100);
    CHECK(!sim.snap().map_peek);  // a click is not enough
    sim.adv(450);
    g_s = sim.snap();
    CHECK(g_s.map_peek);
    CHECK_EQ(g_s.peek_key, 0);  // just the map
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(10);
    CHECK(!sim.snap().map_peek);

    Sim other;  // home style "icon": the peek is the same
    other.app.on_encoder_button(true, other.now_ms);
    other.adv(300);
    CHECK(!other.snap().map_peek);  // 0.3 s is not enough
    other.adv(300);
    CHECK(other.snap().map_peek);
}

// Switching the setting off while a key is held drops the preview.
static void release_trigger_off_sends_on_press() {
    Sim sim;  // default: off
    sim.app.on_key(2, true, sim.now_ms);
    sim.adv(10);
    CHECK_EQ(sim.snap().preview, 0);
    CHECK_EQ(sim.sink.presses(), 1u);  // sent at once, as always
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(30);
}

static void other_screens_return_home_after_the_timeout() {
    Sim sim("vscode-debug", R"(,"home_timeout_s":5)");
    sim.open_menu();
    CHECK(sim.snap().screen == Screen::Menu);
    sim.adv(4000);
    CHECK(sim.snap().screen == Screen::Menu);
    sim.rotate(+1);  // input restarts the countdown
    sim.adv(4000);
    CHECK(sim.snap().screen == Screen::Menu);
    sim.adv(1500);
    CHECK(sim.snap().screen == Screen::Home);

    Sim never("vscode-debug", R"(,"home_timeout_s":0)");
    never.open_menu();
    never.adv(600000);
    CHECK(never.snap().screen == Screen::Menu);
}

static void statistics_screen_counts_and_pages() {
    Sim sim;
    sim.key(0);
    sim.key(0);
    sim.key(2);
    sim.rotate(+1);
    sim.click();
    sim.adv(5000);
    CHECK_EQ(sim.app.stats().key_presses[0], 2u);
    CHECK_EQ(sim.app.stats().key_presses[2], 1u);
    CHECK(sim.app.stats().knob_steps >= 1u);
    CHECK_EQ(sim.app.stats().boots, 1u);
    CHECK(sim.app.stats().powered_s >= 5u);

    sim.open_menu();
    sim.rotate(+1);
    sim.rotate(+1);
    sim.click();  // Settings
    uint8_t row = 0;
    for (int step = 0; step < kSettingsRows && std::strcmp(sim.snap().settings_text[row], "Statistics") != 0; ++step) {
        sim.rotate(+1);
        row = sim.snap().settings_row;
    }
    CHECK(std::strcmp(sim.snap().settings_text[row], "Statistics") == 0);
    sim.click();
    g_s = sim.snap();
    CHECK(g_s.screen == Screen::Stats);
    CHECK(std::strcmp(g_s.stats_title, "Time") == 0);
    CHECK(std::strcmp(g_s.stats_label[1], "Total on") == 0);
    sim.rotate(+1);
    g_s = sim.snap();
    CHECK(std::strcmp(g_s.stats_title, "Usage") == 0);
    CHECK(std::strcmp(g_s.stats_value[0], "3") == 0);       // key presses
    CHECK(std::strncmp(g_s.stats_value[1], "K1", 2) == 0);  // busiest key
    sim.rotate(+1);
    g_s = sim.snap();
    CHECK(std::strcmp(g_s.stats_title, "Keys") == 0);
    CHECK_EQ(g_s.stats_heat[0], 100);
    CHECK_EQ(g_s.stats_heat[2], 50);
    sim.click();  // back to the settings
    CHECK(sim.snap().screen == Screen::Settings);
}

// The statistics are written to flash rarely (every 10 minutes), never on every press.
static void statistics_are_saved_rarely() {
    Sim sim;
    sim.key(0);
    sim.adv(60000);
    CHECK(sim.storage.files.count("/stats.json") == 0);
    sim.adv(600000);
    CHECK(sim.storage.files.count("/stats.json") == 1);
    CHECK(sim.storage.files["/stats.json"].find("\"boots\":1") != std::string::npos);
    Sim again;  // a new boot reads them back and counts itself
    again.storage.files["/stats.json"] = sim.storage.files["/stats.json"];
    again.app.init(again.now_ms);
    CHECK_EQ(again.app.stats().boots, 2u);
    CHECK_EQ(again.app.stats().key_presses[0], 1u);
}

// ---- timer ---------------------------------------------------------------------------------------------------

// A profile whose keys control the timer: K1 toggle 1 min, K2 pomodoro, K3 reset, K4 pause, K5 start with the preset.
static const char* kTimerProfile = R"({"id":"timers","name":"Timers","keys":[
  {"label":"1 min","tap":{"type":"timer","op":"toggle","seconds":60}},
  {"label":"Pomo","tap":{"type":"timer","op":"start","mode":"pomodoro"}},
  {"label":"Reset","tap":{"type":"timer","op":"reset"}},
  {"label":"Pause","tap":{"type":"timer","op":"pause"}},
  {"label":"Go","tap":{"type":"timer","op":"start"}},
  {"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"}]})";

static void timer_keys_start_pause_and_reset() {
    Sim sim("timers", "", kTimerProfile);
    CHECK(std::strcmp(sim.app.active_profile().id, "timers") == 0);
    sim.key(0);
    CHECK(sim.app.timer().state() == Timer::State::Running);
    CHECK(sim.snap().timer_state == 1);
    CHECK(std::strcmp(sim.snap().timer_time, "0:59") == 0 || std::strcmp(sim.snap().timer_time, "1:00") == 0);
    sim.key(3);
    CHECK(sim.app.timer().state() == Timer::State::Paused);
    sim.key(0);  // toggle resumes
    CHECK(sim.app.timer().state() == Timer::State::Running);
    sim.key(2);
    CHECK(sim.app.timer().state() == Timer::State::Idle);
    CHECK_EQ(sim.snap().timer_state, 0);
    CHECK_EQ(sim.sink.presses(), 0u);  // a timer action sends no HID
}

static void timer_pomodoro_key_and_preset_key() {
    Sim sim("timers", "", kTimerProfile);
    sim.key(1);
    CHECK(sim.app.timer().pomodoro());
    CHECK(std::strncmp(sim.snap().timer_caption, "Focus 1/4", 9) == 0);
    sim.key(2);
    sim.key(4);  // start with the selected preset: pomodoro is the default
    CHECK(sim.app.timer().pomodoro());
}

// A countdown that ends wakes a dimmed display, shows "Time!" and goes away with any input (which still acts).
static void timer_finish_wakes_the_display_and_any_input_dismisses_it() {
    Sim sim("timers", R"(,"off_s":60,"home_timeout_s":0)", kTimerProfile);
    sim.key(0);  // 60 s countdown
    sim.adv(61000);
    CHECK(sim.app.timer().state() == Timer::State::Finished);
    g_s = sim.snap();
    CHECK(std::strcmp(g_s.toast, "Time!") == 0);
    CHECK(std::strcmp(g_s.timer_caption, "Time!") == 0);
    CHECK(g_s.power == Power::Active);  // woken by the alarm although nobody touched the pad for 60 s
    sim.key(1);                         // any key: dismisses, and its own action still runs (pomodoro starts)
    CHECK(sim.app.timer().pomodoro());
}

static void timer_screen_choose_start_and_leave() {
    Sim sim;
    sim.open_menu();
    sim.rotate(+1);  // Timer
    sim.click();
    CHECK(sim.snap().screen == Screen::Timer);
    CHECK(std::strcmp(sim.snap().timer_caption, "Pomodoro") == 0);
    CHECK(std::strcmp(sim.snap().timer_time, "25:00") == 0);
    sim.rotate(+1);  // 1 min
    CHECK(std::strcmp(sim.snap().timer_time, "1:00") == 0);
    CHECK(std::strcmp(sim.snap().timer_caption, "Timer") == 0);
    sim.rotate(-1);
    sim.rotate(-1);  // wraps to the longest preset: 1:30:00
    CHECK(std::strcmp(sim.snap().timer_time, "1:30:00") == 0);
    sim.rotate(+1);
    sim.rotate(+1);  // 1 min again
    sim.click();     // start
    CHECK(sim.app.timer().state() == Timer::State::Running);
    sim.click();  // pause
    CHECK(sim.app.timer().state() == Timer::State::Paused);
    sim.rotate(+1);  // turning while paused = cancel
    CHECK(sim.app.timer().state() == Timer::State::Idle);
    sim.click();     // start again
    sim.rotate(+1);  // turning while running does nothing by accident
    CHECK(sim.snap().screen == Screen::Timer);
    CHECK(sim.app.timer().state() == Timer::State::Running);
    // the way out is press + turn (the selector); releasing on the same profile goes to Home, the timer goes on
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(100);
    sim.rotate(+1);
    CHECK(sim.snap().screen == Screen::Selector);
    sim.rotate(-1);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(60);
    CHECK(sim.snap().screen == Screen::Home);
    CHECK(sim.app.timer().state() == Timer::State::Running);
}

// A long press on the Timer page cancels a timer; with none, it goes back to the menu.
static void timer_long_press_cancels_then_leaves() {
    Sim sim("vscode-debug", R"(,"home_timeout_s":0)");
    sim.open_menu();
    sim.rotate(+1);
    sim.click();  // Timer page
    sim.click();  // start the pomodoro
    CHECK(sim.app.timer().state() == Timer::State::Running);
    sim.long_press();
    CHECK(sim.app.timer().state() == Timer::State::Idle);
    CHECK(sim.snap().screen == Screen::Timer);  // stays on the page
    sim.long_press();
    CHECK(sim.snap().screen == Screen::Menu);
}

// The knob press that dismisses a finished timer must not start a new one on release.
static void timer_dismissing_click_does_not_restart() {
    Sim sim("timers", R"(,"home_timeout_s":0)", kTimerProfile);
    sim.open_menu();
    sim.rotate(+1);
    sim.click();  // Timer screen
    sim.rotate(+1);
    sim.click();  // 1 min countdown running
    sim.adv(61000);
    CHECK(sim.app.timer().state() == Timer::State::Finished);
    sim.click();
    CHECK(sim.app.timer().state() == Timer::State::Idle);
    sim.click();  // a real second click starts again
    CHECK(sim.app.timer().state() == Timer::State::Running);
}

static void timer_runs_on_while_other_screens_are_open() {
    Sim sim("timers", "", kTimerProfile);
    sim.key(0);
    sim.open_menu();
    CHECK(sim.snap().screen == Screen::Menu);
    sim.adv(30000);
    CHECK(sim.snap().timer_state == 1);
    CHECK(sim.snap().timer_fraction < 600);
}

// ---- double tap, triple tap and combos -----------------------------------------------------------------------

// K1: tap A, tap2 B, tap3 C. K2+K3 combo = media mute. K4 has hold + tap2. K5 plain.
static const char* kGestureProfile = R"({"id":"gest","name":"Gest","keys":[
  {"label":"Multi","tap":{"type":"keys","keys":"A"},"tap2":{"type":"keys","keys":"B"},"tap3":{"type":"keys","keys":"C"}},
  {"label":"Two","tap":{"type":"keys","keys":"D"}},
  {"label":"Three","tap":{"type":"keys","keys":"E"}},
  {"label":"Hold","tap":{"type":"keys","keys":"F"},"hold":{"type":"keys","keys":"G"},"tap2":{"type":"keys","keys":"H"}},
  {"label":"Plain","tap":{"type":"keys","keys":"I"}},
  {"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"}],
  "combos":[{"keys":[2,3],"action":{"type":"media","code":"MUTE"}}]})";

static void tap_hid(Sim& sim, uint8_t key_index, int taps) {
    for (int tap = 0; tap < taps; ++tap) {
        sim.app.on_key(key_index, true, sim.now_ms);
        sim.adv(40);
        sim.app.on_key(key_index, false, sim.now_ms);
        sim.adv(60);
    }
}

static void single_double_triple_tap_run_their_own_action() {
    Sim sim("gest", "", kGestureProfile);
    tap_hid(sim, 0, 1);
    sim.adv(300);  // tap_ms passes: the single tap fires
    CHECK_EQ(sim.sink.presses(), 1u);
    CHECK_EQ(sim.sink.kb[0].first_key, 0x04);  // A

    Sim double_sim("gest", "", kGestureProfile);
    tap_hid(double_sim, 0, 2);
    double_sim.adv(300);
    CHECK_EQ(double_sim.sink.presses(), 1u);          // only the double tap, not the single as well
    CHECK_EQ(double_sim.sink.kb[0].first_key, 0x05);  // B

    Sim triple_sim("gest", "", kGestureProfile);
    tap_hid(triple_sim, 0, 3);
    triple_sim.adv(300);
    CHECK_EQ(triple_sim.sink.presses(), 1u);
    CHECK_EQ(triple_sim.sink.kb[0].first_key, 0x06);  // C
}

// The map marks the keys that have other actions (hold, double tap, triple tap, combo) and names the gesture that ran.
static void map_marks_the_extra_actions_of_a_key() {
    Sim sim("gest", "", kGestureProfile);
    g_s = sim.snap();
    CHECK_EQ(g_s.map_extras[0], kExtraTap2 | kExtraTap3);
    CHECK_EQ(g_s.map_extras[1], kExtraCombo);  // K2 + K3 are a combo
    CHECK_EQ(g_s.map_extras[2], kExtraCombo);
    CHECK_EQ(g_s.map_extras[3], kExtraHold | kExtraTap2);
    CHECK_EQ(g_s.map_extras[4], 0);
}

static void map_note_names_the_gesture_that_ran() {
    Sim sim("gest", "", kGestureProfile);
    CHECK(sim.snap().map_note[0] == '\0');
    tap_hid(sim, 0, 2);
    sim.adv(300);  // the double tap is recognised
    g_s = sim.snap();
    CHECK(std::strncmp(g_s.map_note, "x2 ", 3) == 0);
    sim.adv(2000);  // the note goes away by itself
    CHECK(sim.snap().map_note[0] == '\0');

    sim.app.on_key(3, true, sim.now_ms);  // K4: hold
    sim.adv(700);
    g_s = sim.snap();
    CHECK(std::strncmp(g_s.map_note, "hold ", 5) == 0);
    sim.app.on_key(3, false, sim.now_ms);
    sim.adv(10);

    sim.adv(2000);
    tap_hid(sim, 4, 1);  // K5: a plain tap has no prefix
    sim.adv(300);
    g_s = sim.snap();
    CHECK(g_s.map_note[0] != '\0');
    CHECK(std::strncmp(g_s.map_note, "x2 ", 3) != 0);
}

// With "trigger at release" the line shows the gesture while the key is held, and keeps it after the release.
static void map_note_with_release_trigger() {
    Sim sim("gest", R"(,"release_trigger":true)", kGestureProfile);
    sim.app.on_key(3, true, sim.now_ms);  // K4 has a hold action: first the tap is shown, then the hold
    sim.adv(100);
    g_s = sim.snap();
    CHECK(g_s.map_note[0] != '\0');
    CHECK(std::strncmp(g_s.map_note, "hold ", 5) != 0);
    sim.adv(600);
    CHECK(std::strncmp(sim.snap().map_note, "hold ", 5) == 0);
    sim.app.on_key(3, false, sim.now_ms);
    sim.adv(100);
    CHECK(std::strncmp(sim.snap().map_note, "hold ", 5) == 0);  // the action that has just run stays named a while
    sim.adv(2000);
    CHECK(sim.snap().map_note[0] == '\0');
}

static void a_plain_key_is_not_delayed_by_multi_tap_keys() {
    Sim sim("gest", "", kGestureProfile);
    sim.app.on_key(4, true, sim.now_ms);
    CHECK_EQ(sim.sink.presses(), 1u);  // at once
    CHECK_EQ(sim.sink.kb[0].first_key, 0x0C);
}

// With the knob held, pressing a key shows everything it does (tap, hold, double tap...), and still runs its Fn action.
static void the_peek_shows_the_actions_of_a_pressed_key() {
    Sim sim("gest", "", kGestureProfile);
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(700);                         // the peek is on
    sim.app.on_key(3, true, sim.now_ms);  // K4: tap F, hold G, double tap H
    sim.adv(30);
    g_s = sim.snap();
    CHECK_EQ(g_s.peek_key, 4);
    CHECK(std::strstr(g_s.peek_title, "K4") != nullptr);
    CHECK(std::strstr(g_s.peek_lines[0], "tap") != nullptr);
    CHECK(std::strstr(g_s.peek_lines[1], "hold") != nullptr);
    CHECK(std::strstr(g_s.peek_lines[2], "x2") != nullptr);
    CHECK_EQ(g_s.peek_lines[3][0], '\0');  // no triple tap
    sim.app.on_key(3, false, sim.now_ms);
    sim.adv(3000);  // the detail goes away on its own
    CHECK_EQ(sim.snap().peek_key, 0);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(60);
    // a key pressed before the peek is on shows nothing
    Sim early("gest", "", kGestureProfile);
    early.app.on_encoder_button(true, early.now_ms);
    early.adv(100);
    early.app.on_key(3, true, early.now_ms);
    early.adv(900);
    CHECK_EQ(early.snap().peek_key, 0);
}

// A profile can name a key's other actions: the peek, the Test screen and the line under the map use the name.
static const char* kLabelledProfile = R"({"id":"named","name":"Named","keys":[
  {"label":"Line","tap":{"type":"keys","keys":"L"},"hold":{"type":"keys","keys":"R"},"hold_label":"Rect",
   "tap2":{"type":"keys","keys":"C"},"tap2_label":"Circle"},
  {"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"}]})";

static void action_names_replace_the_automatic_description() {
    Sim sim("named", "", kLabelledProfile);
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(700);
    sim.app.on_key(0, true, sim.now_ms);
    sim.adv(30);
    g_s = sim.snap();
    CHECK_EQ(g_s.peek_key, 1);
    CHECK(std::strstr(g_s.peek_lines[0], "tap") != nullptr);  // no name for the tap: described ("L")
    CHECK(std::strcmp(g_s.peek_lines[1], "hold Rect") == 0);
    CHECK(std::strcmp(g_s.peek_lines[2], "x2 Circle") == 0);
    sim.app.on_key(0, false, sim.now_ms);
    sim.adv(60);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(60);
    // the Test screen shows the name of a held key's action too
    Sim test_sim("named", "", kLabelledProfile);
    test_sim.open_menu();
    test_sim.click();  // Test
    test_sim.app.on_key(0, true, test_sim.now_ms);
    test_sim.adv(500);  // long enough for the hold action
    CHECK(std::strcmp(test_sim.snap().test_line2, "Rect") == 0);
}

// The message duration setting governs the key detail of the peek (and the other messages): 0.5 s here.
static void the_message_duration_setting_applies_to_the_peek_detail() {
    Sim sim("gest", R"(,"message_ms":500)", kGestureProfile);
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(700);
    sim.app.on_key(3, true, sim.now_ms);
    sim.adv(30);
    sim.app.on_key(3, false, sim.now_ms);
    sim.adv(100);
    CHECK_EQ(sim.snap().peek_key, 4);  // still there shortly after the release
    sim.adv(700);
    CHECK_EQ(sim.snap().peek_key, 0);  // gone after 0.5 s (the default 2 s would still show it)
    // and it is a row of the settings screen
    Sim row_sim;
    row_sim.open_menu();
    row_sim.rotate(+1);
    row_sim.rotate(+1);
    row_sim.click();  // Settings
    bool found = false;
    for (int row = 0; row < row_sim.snap().settings_count; ++row)
        found = found || std::strncmp(row_sim.snap().settings_text[row], "Messages", 8) == 0;
    CHECK(found);
}

// The message on Home names the gesture that ran: a double tap must not look like a single tap.
static void the_home_message_names_the_gesture() {
    Sim sim("named", "", kLabelledProfile);
    tap_hid(sim, 0, 1);
    sim.adv(300);
    CHECK(std::strcmp(sim.snap().toast, "Line") == 0);  // a single tap: the key's name
    tap_hid(sim, 0, 2);
    sim.adv(400);
    CHECK(std::strcmp(sim.snap().toast, "x2 Circle") == 0);  // the double tap: its own name
    sim.app.on_key(0, true, sim.now_ms);
    sim.adv(500);
    CHECK(std::strcmp(sim.snap().toast, "hold Rect") == 0);
    sim.app.on_key(0, false, sim.now_ms);
    sim.adv(60);
}

static void hold_and_double_tap_on_one_key() {
    Sim sim("gest", "", kGestureProfile);
    sim.app.on_key(3, true, sim.now_ms);
    sim.adv(500);
    CHECK_EQ(sim.sink.kb.back().first_key, 0x0A);  // G (hold)
    sim.app.on_key(3, false, sim.now_ms);
    sim.adv(50);
    Sim second_sim("gest", "", kGestureProfile);
    tap_hid(second_sim, 3, 2);
    second_sim.adv(300);
    CHECK_EQ(second_sim.sink.presses(), 1u);
    CHECK_EQ(second_sim.sink.kb[0].first_key, 0x0B);  // H
}

static void combo_runs_its_action_and_not_the_keys() {
    Sim sim("gest", "", kGestureProfile);
    sim.app.on_key(1, true, sim.now_ms);
    sim.adv(20);
    sim.app.on_key(2, true, sim.now_ms);
    sim.adv(100);
    CHECK_EQ(sim.sink.presses(), 0u);       // neither D nor E
    CHECK(!sim.sink.consumer_log.empty());  // mute
    CHECK_EQ(sim.sink.consumer_log.back(), 0xE2);
    sim.app.on_key(1, false, sim.now_ms);
    sim.adv(20);
    CHECK_EQ(sim.sink.consumer_log.back(), 0);  // released with the first key
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(300);
    CHECK_EQ(sim.sink.presses(), 0u);
    CHECK_EQ(sim.app.stats().key_presses[1], 1u);
    CHECK_EQ(sim.app.stats().key_presses[2], 1u);
}

static void combo_keys_alone_still_work() {
    Sim sim("gest", "", kGestureProfile);
    sim.key(1);  // K2 alone: acts after the combo window
    CHECK_EQ(sim.sink.presses(), 1u);
    CHECK_EQ(sim.sink.kb[0].first_key, 0x07);  // D
    CHECK(sim.sink.consumer_log.empty());
}

static void combo_window_is_a_setting() {
    Sim sim("gest", R"(,"combo_ms":20)", kGestureProfile);
    sim.app.on_key(1, true, sim.now_ms);
    sim.adv(40);  // later than 20 ms: not a combo any more
    sim.app.on_key(2, true, sim.now_ms);
    sim.adv(60);
    CHECK_EQ(sim.sink.presses(), 2u);
    CHECK(sim.sink.consumer_log.empty());
}

static void release_trigger_previews_and_fires_a_combo_at_release() {
    Sim sim("gest", R"(,"release_trigger":true)", kGestureProfile);
    sim.app.on_key(1, true, sim.now_ms);
    sim.adv(10);
    sim.app.on_key(2, true, sim.now_ms);
    sim.adv(100);
    g_s = sim.snap();
    CHECK_EQ(g_s.preview, 1);
    CHECK(std::strstr(g_s.preview_line1, "K2 + K3") != nullptr);
    CHECK(sim.sink.consumer_log.empty());  // nothing sent while held
    sim.app.on_key(1, false, sim.now_ms);
    sim.adv(10);
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(100);
    CHECK(!sim.sink.consumer_log.empty());
    CHECK_EQ(sim.snap().preview, 0);
}

static void release_trigger_combo_can_be_cancelled() {
    Sim sim("gest", R"(,"release_trigger":true)", kGestureProfile);
    sim.app.on_key(1, true, sim.now_ms);
    sim.adv(10);
    sim.app.on_key(2, true, sim.now_ms);
    sim.adv(100);
    sim.rotate(+1);
    CHECK_EQ(sim.snap().preview, 2);
    sim.app.on_key(1, false, sim.now_ms);
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(100);
    CHECK(sim.sink.consumer_log.empty());
    CHECK_EQ(sim.snap().preview, 0);
}

static void test_screen_names_double_taps_and_combos() {
    Sim sim("gest", "", kGestureProfile);
    sim.open_menu();
    sim.click();  // Test screen
    CHECK(sim.snap().screen == Screen::Test);
    tap_hid(sim, 0, 2);
    sim.adv(300);
    CHECK(std::strstr(sim.snap().test_line1, "K1 x2") != nullptr);
    sim.app.on_key(1, true, sim.now_ms);
    sim.adv(10);
    sim.app.on_key(2, true, sim.now_ms);
    sim.adv(50);
    CHECK(std::strstr(sim.snap().test_line1, "K2+K3") != nullptr);
    sim.app.on_key(1, false, sim.now_ms);
    sim.app.on_key(2, false, sim.now_ms);
    sim.adv(50);
}

// ---- repeating macros ----------------------------------------------------------------------------------------

// K1 toggle loop of [A, 30 ms], K2 held loop, K3 repeat x3, K4 next profile, K5 toggle loop with a hold on K6.
static const char* kLoopProfile = R"({"id":"loops","name":"Loops","keys":[
  {"label":"Toggle","tap":{"type":"seq","loop":"toggle","steps":[{"type":"keys","keys":"A"},{"type":"delay","ms":30}]}},
  {"label":"Held","tap":{"type":"seq","loop":"held","steps":[{"type":"keys","keys":"B"},{"type":"delay","ms":30}]}},
  {"label":"x3","tap":{"type":"seq","repeat":3,"steps":[{"type":"keys","keys":"C"},{"type":"delay","ms":30}]}},
  {"label":"Next","tap":{"type":"profile","target":"next"}},
  {"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"}]})";

static size_t reports_with(Sim& sim, uint8_t usage) {
    size_t count = 0;
    for (const auto& report : sim.sink.kb)
        count += report.first_key == usage;
    return count;
}

static void toggle_key_starts_and_stops_a_loop() {
    Sim sim("loops", "", kLoopProfile);
    sim.key(0);
    sim.adv(500);
    CHECK(sim.app.busy());
    CHECK(reports_with(sim, 0x04) >= 4);
    sim.key(0);  // press again
    CHECK(!sim.app.busy());
    const size_t presses = reports_with(sim, 0x04);
    sim.adv(500);
    CHECK_EQ(reports_with(sim, 0x04), presses);
}

static void held_key_loops_while_down() {
    Sim sim("loops", "", kLoopProfile);
    sim.app.on_key(1, true, sim.now_ms);
    sim.adv(500);
    CHECK(sim.app.busy());
    CHECK(reports_with(sim, 0x05) >= 4);
    sim.app.on_key(1, false, sim.now_ms);
    sim.adv(20);
    CHECK(!sim.app.busy());
}

static void repeat_key_runs_three_times() {
    Sim sim("loops", "", kLoopProfile);
    sim.key(2);
    sim.adv(1000);
    CHECK_EQ(reports_with(sim, 0x06), 3u);
    CHECK(!sim.app.busy());
}

// The knob button is the panic button of a loop that has no end of its own.
static void pressing_the_knob_stops_a_toggle_loop() {
    Sim sim("loops", "", kLoopProfile);
    sim.key(0);
    sim.adv(200);
    CHECK(sim.app.busy());
    sim.app.on_encoder_button(true, sim.now_ms);
    CHECK(!sim.app.busy());
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(700);
    CHECK(!sim.app.busy());
}

// A profile change is not held up by a loop: it stops the loop first.
static void a_profile_switch_stops_a_loop() {
    Sim sim("loops", "", kLoopProfile);
    sim.key(0);
    sim.adv(200);
    CHECK(sim.app.busy());
    sim.app.profiles_changed();  // e.g. the web app saved this profile
    CHECK(!sim.app.busy());
}

static void a_double_tap_loop_runs_once() {
    const char* json = R"({"id":"loops2","name":"L2","keys":[
      {"label":"Multi","tap":{"type":"keys","keys":"X"},
       "tap2":{"type":"seq","loop":"held","steps":[{"type":"keys","keys":"D"},{"type":"delay","ms":30}]}},
      {"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"}]})";
    Sim         sim("loops2", "", json);
    tap_hid(sim, 0, 2);
    sim.adv(1000);
    CHECK_EQ(reports_with(sim, 0x07), 1u);  // D once, not forever
    CHECK(!sim.app.busy());
}

// ---- custom icons and key colours ----------------------------------------------------------------------------

static const char* kIconProfile = R"({"id":"icons","name":"Icons","icon":"custom:logo","color":"#112233","keys":[
  {"label":"A","icon":"star","color":"#FF8800"},{"label":"B","icon":"custom:pic"},{"label":"C","color":"#00FF00"},
  {"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"}]})";

static void custom_icons_reach_the_display_snapshot() {
    Sim sim("icons", "", kIconProfile);
    g_s = sim.snap();
    CHECK_EQ(g_s.icon, kIconCustom);
    CHECK(std::strcmp(g_s.icon_id, "logo") == 0);
    g_s = sim.snap();  // the map data is filled on Home (the peek shows it)
    CHECK_EQ(g_s.map_icons[0], icon_from_name("star", 4));
    CHECK_EQ(g_s.map_colors[0], 0xFFFF8800u);
    CHECK_EQ(g_s.map_icons[1], kIconCustom);
    CHECK(std::strcmp(g_s.map_icon_ids[1], "pic") == 0);
    CHECK_EQ(g_s.map_colors[1], 0u);
    CHECK_EQ(g_s.map_icons[2], kIconNone);
    CHECK_EQ(g_s.map_colors[2], 0xFF00FF00u);
}

static void storing_an_icon_changes_the_generation() {
    Sim                  sim("icons", "", kIconProfile);
    const uint32_t       before = sim.snap().icon_gen;
    std::vector<uint8_t> pixels(64, 200);
    CHECK(sim.icon_store.put("logo", icons::Format::Mask, 8, 8, pixels.data(), pixels.size()));
    sim.adv(5);
    CHECK(sim.snap().icon_gen != before);
}

// ---- screensaver and the timer ---------------------------------------------------------------------------------

static void a_running_timer_keeps_the_display_awake() {
    Sim sim("timers", R"(,"off_s":20,"home_timeout_s":0)", kTimerProfile);
    sim.key(0);  // 60 s countdown
    sim.adv(30000);
    CHECK(sim.app.timer().state() == Timer::State::Running);
    CHECK(sim.snap().power == Power::Active);  // no screensaver although off_s = 20 has passed
    Sim idle("timers", R"(,"off_s":20,"home_timeout_s":0)", kTimerProfile);
    idle.adv(30000);
    CHECK(idle.snap().power == Power::Off);  // without a timer it does enter
}

static void a_paused_timer_lets_the_screensaver_in() {
    Sim sim("timers", R"(,"off_s":20,"home_timeout_s":0)", kTimerProfile);
    sim.key(0);
    sim.key(3);  // pause
    sim.adv(30000);
    CHECK(sim.snap().power == Power::Off);
}

static void a_finished_timer_keeps_the_display_awake_until_dismissed() {
    Sim sim("timers", R"(,"off_s":20,"home_timeout_s":0)", kTimerProfile);
    sim.key(0);
    sim.adv(61000 + 30000);  // finished 30 s ago
    CHECK(sim.app.timer().state() == Timer::State::Finished);
    CHECK(sim.snap().power == Power::Active);
}

// With a timer running, resting means being on the Timer page; without one it is Home.
static void the_pad_rests_on_the_timer_page_while_a_timer_runs() {
    Sim sim("timers", R"(,"home_timeout_s":20)", kTimerProfile);
    sim.key(0);  // start from a key, still on Home
    CHECK(sim.snap().screen == Screen::Home);
    sim.adv(19000);
    CHECK(sim.snap().screen == Screen::Home);
    sim.adv(3000);
    CHECK(sim.snap().screen == Screen::Timer);
    // from the menu too
    sim.long_press();  // on the Timer page with a running timer: cancels it (so use the key again)
    sim.key(0);
    sim.app.on_encoder_button(true, sim.now_ms);  // leave to Home: press + turn there and back
    sim.adv(100);
    sim.rotate(+1);
    sim.rotate(-1);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(60);
    CHECK(sim.snap().screen == Screen::Home);
    sim.open_menu();  // menu
    CHECK(sim.snap().screen == Screen::Menu);
    sim.adv(21000);
    CHECK(sim.snap().screen == Screen::Timer);
    // and once the timer is gone, the usual way back
    sim.key(2);  // reset (a key still works on the Timer page)
    CHECK(sim.app.timer().state() == Timer::State::Idle);
    sim.adv(21000);
    CHECK(sim.snap().screen == Screen::Home);
}

static void keys_work_on_the_timer_page() {
    Sim sim("gest", R"(,"home_timeout_s":0)", kGestureProfile);
    sim.open_menu();
    sim.rotate(+1);
    sim.click();  // Timer page
    CHECK(sim.snap().screen == Screen::Timer);
    sim.key(4);  // K5 "Plain" = I
    CHECK_EQ(sim.sink.presses(), 1u);
    CHECK_EQ(sim.sink.kb[0].first_key, 0x0C);
}

static void timer_colours_and_screensaver_reach_the_snapshot() {
    Sim sim(
        "vscode-debug",
        R"(,"timer_work":"#112233","timer_rest":"","standby":"icon","standby_text":"HELLO","standby_icon":"star","standby_color":"#FF0000","standby_level":30)");
    g_s = sim.snap();
    CHECK_EQ(g_s.timer_color_work, 0x112233u);
    CHECK_EQ(g_s.timer_color_rest, 0u);  // back to the default
    CHECK_EQ(g_s.timer_color_done, 0xE5484Du);
    CHECK_EQ(g_s.standby_style, 1);
    CHECK(std::strcmp(g_s.standby_text, "HELLO") == 0);
    CHECK_EQ(g_s.standby_icon, icon_from_name("star", 4));
    CHECK_EQ(g_s.standby_color, 0xFF0000u);
    CHECK_EQ(g_s.standby_level, 30);
}

static void the_screensaver_icon_defaults_to_the_profile_icon() {
    Sim sim("vscode-debug", R"(,"standby":"icon")");
    CHECK_EQ(sim.snap().standby_icon, sim.app.active_profile().icon);
}

// ---- choosing a profile from the menu --------------------------------------------------------------------------

static void the_old_way_still_works() {
    Sim       sim;
    const int before = sim.app.active_index();
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(50);
    sim.rotate(+1);
    CHECK(sim.snap().screen == Screen::Selector);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(20);
    CHECK(sim.snap().screen == Screen::Home);
    CHECK_EQ(sim.app.active_index(), (before + 1) % sim.snap().sel_count);
}

static void custom_timers_appear_on_the_timer_page() {
    Sim sim("vscode-debug", R"(,"timer_presets":[240])", nullptr);
    sim.open_menu();
    sim.rotate(+1);  // Test -> Timer
    sim.click();     // Timer page
    CHECK(sim.snap().screen == Screen::Timer);
    CHECK(std::strcmp(sim.snap().timer_time, "25:00") == 0);  // pomodoro first
    for (int step = 0; step < 4; ++step)
        sim.rotate(+1);  // 1, 2, 3, 4 minutes
    CHECK(std::strcmp(sim.snap().timer_time, "4:00") == 0);
    CHECK(std::strcmp(sim.snap().timer_caption, "Timer") == 0);
    sim.click();
    CHECK(sim.app.timer().state() == Timer::State::Running);
    CHECK_EQ(sim.app.timer().total_s(), 240u);
}

int main() {
    boot_state();
    key_sends_hid_and_releases();
    key_with_hold_tap_and_hold();
    encoder_rotation_and_click_send_pulses();
    fn_layer_switches_profile();
    selector_changes_profile_on_release();
    timer_keys_start_pause_and_reset();
    timer_pomodoro_key_and_preset_key();
    timer_finish_wakes_the_display_and_any_input_dismisses_it();
    timer_screen_choose_start_and_leave();
    timer_dismissing_click_does_not_restart();
    custom_timers_appear_on_the_timer_page();
    timer_long_press_cancels_then_leaves();
    a_running_timer_keeps_the_display_awake();
    a_paused_timer_lets_the_screensaver_in();
    a_finished_timer_keeps_the_display_awake_until_dismissed();
    the_pad_rests_on_the_timer_page_while_a_timer_runs();
    keys_work_on_the_timer_page();
    timer_colours_and_screensaver_reach_the_snapshot();
    the_screensaver_icon_defaults_to_the_profile_icon();
    timer_runs_on_while_other_screens_are_open();
    single_double_triple_tap_run_their_own_action();
    a_plain_key_is_not_delayed_by_multi_tap_keys();
    hold_and_double_tap_on_one_key();
    the_peek_shows_the_actions_of_a_pressed_key();
    action_names_replace_the_automatic_description();
    the_home_message_names_the_gesture();
    the_message_duration_setting_applies_to_the_peek_detail();
    combo_runs_its_action_and_not_the_keys();
    combo_keys_alone_still_work();
    combo_window_is_a_setting();
    release_trigger_previews_and_fires_a_combo_at_release();
    release_trigger_combo_can_be_cancelled();
    test_screen_names_double_taps_and_combos();
    toggle_key_starts_and_stops_a_loop();
    held_key_loops_while_down();
    repeat_key_runs_three_times();
    pressing_the_knob_stops_a_toggle_loop();
    a_profile_switch_stops_a_loop();
    a_double_tap_loop_runs_once();
    custom_icons_reach_the_display_snapshot();
    storing_an_icon_changes_the_generation();
    the_old_way_still_works();
    no_display_long_press_opens_no_menu();
    menu_test_screen_sends_nothing();
    release_trigger_fires_at_release();
    release_trigger_can_be_cancelled_with_the_knob();
    release_trigger_with_hold_action();
    release_trigger_off_sends_on_press();
    map_as_home_lights_the_keys();
    map_as_home_with_release_trigger();
    map_as_home_shows_the_fn_layer_while_the_knob_is_held();
    map_as_home_long_hold_keeps_the_fn_layer();
    press_and_turn_selects_a_profile_or_the_menu();
    the_menu_has_no_profiles_entry();
    map_marks_the_extra_actions_of_a_key();
    map_note_names_the_gesture_that_ran();
    map_note_with_release_trigger();
    other_screens_return_home_after_the_timeout();
    statistics_screen_counts_and_pages();
    statistics_are_saved_rarely();
    settings_edit_changes_os_and_primary();
    update_firmware_needs_two_clicks();
    gesture_timings_and_encoder_invert_come_from_settings();
    remote_test_blocks_hid_but_reports_events();
    no_events_without_host();
    power_states();
    deleting_active_profile_falls_back();
    put_active_profile_reloads_it();
    text_macro_defers_profile_switch();
    return test_failures();
}
