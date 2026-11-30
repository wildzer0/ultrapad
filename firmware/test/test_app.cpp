// End-to-end tests of App (gestures + executor + profiles + UI state) without hardware.
#include <cstring>
#include <string>
#include <vector>

#include "app/app.h"
#include "mem_storage.h"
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
    MemStorage storage;
    Sink       sink;
    App        app;
    uint32_t   now_ms = 1000;

    explicit Sim(const char* active = "vscode-debug", const char* settings_extra = "") : app(storage, sink) {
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

static void fn_layer_switches_profile() {
    Sim sim;
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(20);
    sim.app.on_key(8, true, sim.now_ms);  // K9 fn = next profile
    sim.adv(20);
    sim.app.on_key(8, false, sim.now_ms);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(50);
    CHECK(std::strcmp(sim.app.active_profile().id, "windows") == 0);  // after vscode-debug in id order
    CHECK_EQ(sim.sink.presses(), 0u);
    CHECK(std::strcmp(sim.app.settings().active, "windows") == 0);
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

static void encoder_button_switches_profiles() {
    Sim sim;
    sim.app.set_encoder_button_profiles(true);
    const int start = sim.app.active_index();
    sim.rotate(+1);  // plain rotation still runs the profile action
    sim.adv(100);    // let the press/release pulse finish
    const size_t after_rotation = sim.sink.kb.size() + sim.sink.consumer_log.size();
    CHECK(after_rotation > 0u);
    sim.click();
    sim.adv(20);
    CHECK_EQ(sim.app.active_index(), (start + 1) % static_cast<int>(kDefaultProfileCount));
    CHECK_EQ(sim.sink.kb.size() + sim.sink.consumer_log.size(), after_rotation);  // click action did not run
    sim.long_press();
    sim.adv(20);
    CHECK_EQ(sim.app.active_index(), start);   // long press = back
    CHECK(sim.snap().screen == Screen::Home);  // no menu
    // wrap-around backwards from the first profile
    while (sim.app.active_index() != 0) {
        sim.long_press();
        sim.adv(20);
    }
    sim.long_press();
    sim.adv(20);
    CHECK_EQ(sim.app.active_index(), static_cast<int>(kDefaultProfileCount) - 1);
    // press + rotate: no selector, no profile change
    const int before = sim.app.active_index();
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(20);
    sim.rotate(+1);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(20);
    CHECK(sim.snap().screen == Screen::Home);
    CHECK_EQ(sim.app.active_index(), before);
    CHECK_EQ(sim.sink.kb.size() + sim.sink.consumer_log.size(), after_rotation);
}

static void menu_test_screen_sends_nothing() {
    Sim sim;
    sim.long_press();
    CHECK(sim.snap().screen == Screen::Menu);
    sim.rotate(+1);  // Map -> Test
    sim.click();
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

static void map_screen_and_fn_layer() {
    Sim sim;
    sim.long_press();
    sim.click();  // Map
    CHECK(sim.snap().screen == Screen::Map);
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(10);
    g_s = sim.snap();
    CHECK(g_s.map_fn_layer);
    CHECK(std::strcmp(g_s.map_labels[0], "Continue") == 0);
    CHECK(std::strcmp(g_s.map_fn_labels[8], "Next prof") == 0);
    sim.adv(700);  // long press while on the map: stays on the map
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(10);
    CHECK(sim.snap().screen == Screen::Map);
    sim.click();
    CHECK(sim.snap().screen == Screen::Menu);
}

static void settings_edit_changes_os_and_primary() {
    Sim sim;
    sim.long_press();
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
    sim.long_press();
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

// The module has no backlight pin: "Bright" and "Dim" would do nothing, so the pad does not list them.
static void settings_screen_hides_brightness_and_dim_without_backlight_pin() {
    Sim sim;
    sim.long_press();
    sim.rotate(+1);
    sim.rotate(+1);
    sim.click();  // Settings
    const UiSnapshot snapshot = sim.snap();
    CHECK_EQ(snapshot.settings_count, cfg::kLcdHasBacklightPin ? 9 : 7);
    for (int row = 0; row < snapshot.settings_count; ++row) {
        CHECK(std::strncmp(snapshot.settings_text[row], "Bright", 6) != 0 || cfg::kLcdHasBacklightPin);
        CHECK(std::strncmp(snapshot.settings_text[row], "Dim", 3) != 0 || cfg::kLcdHasBacklightPin);
    }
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
    // A 350 ms press now opens the menu (the default 600 ms would not).
    sim.app.on_encoder_button(true, sim.now_ms);
    sim.adv(350);
    sim.app.on_encoder_button(false, sim.now_ms);
    sim.adv(10);
    CHECK(sim.snap().screen == Screen::Menu);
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
    sim.adv(29000);
    CHECK(sim.snap().power == Power::Active);
    sim.adv(2000);
    CHECK(sim.snap().power == Power::Dim);
    sim.adv(95000);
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

int main() {
    boot_state();
    key_sends_hid_and_releases();
    key_with_hold_tap_and_hold();
    encoder_rotation_and_click_send_pulses();
    fn_layer_switches_profile();
    selector_changes_profile_on_release();
    no_display_long_press_opens_no_menu();
    encoder_button_switches_profiles();
    menu_test_screen_sends_nothing();
    map_screen_and_fn_layer();
    settings_edit_changes_os_and_primary();
    update_firmware_needs_two_clicks();
    settings_screen_hides_brightness_and_dim_without_backlight_pin();
    gesture_timings_and_encoder_invert_come_from_settings();
    remote_test_blocks_hid_but_reports_events();
    no_events_without_host();
    power_states();
    deleting_active_profile_falls_back();
    put_active_profile_reloads_it();
    text_macro_defers_profile_switch();
    return test_failures();
}
