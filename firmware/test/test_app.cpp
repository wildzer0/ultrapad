// End-to-end tests of App (gestures + executor + profiles + UI state) without hardware.
#include <cstring>
#include <string>
#include <vector>

#include "app/app.h"
#include "mem_storage.h"
#include "test_util.h"

struct Sink : HidSink {
  struct Kb { uint8_t mods; uint8_t k0; };
  std::vector<Kb> kb;
  std::vector<uint16_t> consumer_log;
  void keyboard(uint8_t mods, const uint8_t keys[6]) override { kb.push_back({mods, keys[0]}); }
  void consumer(uint16_t u) override { consumer_log.push_back(u); }
  void mouse(uint8_t, int8_t, int8_t) override {}
  size_t presses() const {
    size_t n = 0;
    for (const auto& k : kb) n += k.k0 != 0;
    return n;
  }
};

struct Sim {
  MemStorage fs;
  Sink sink;
  App app;
  uint32_t t = 1000;

  explicit Sim(const char* active = "vscode-debug", const char* settings_extra = "")
      : app(fs, sink) {
    fs.files["/settings.json"] = std::string(R"({"active":")") + active + "\"" + settings_extra + "}";
    app.init(t);
  }
  void adv(uint32_t ms) {
    for (uint32_t i = 0; i < ms; ++i) app.tick(++t);
  }
  void key(uint8_t k, uint32_t hold_ms = 50) {
    app.on_key(k, true, t);
    adv(hold_ms);
    app.on_key(k, false, t);
    adv(30);
  }
  void click() {
    app.on_encoder_button(true, t);
    adv(50);
    app.on_encoder_button(false, t);
    adv(10);
  }
  void long_press() {
    app.on_encoder_button(true, t);
    adv(650);
    app.on_encoder_button(false, t);
    adv(10);
  }
  void rotate(int8_t d) { app.on_encoder_rotate(d, t); adv(5); }
  UiSnapshot snap() {
    UiSnapshot s;
    app.read_snapshot(&s);
    return s;
  }
};

static UiSnapshot g_s;  // keep large structs off the stack

static void boot_state() {
  Sim s;
  CHECK(std::strcmp(s.app.active_profile().id, "vscode-debug") == 0);
  g_s = s.snap();
  CHECK(g_s.screen == Screen::Home);
  CHECK(std::strcmp(g_s.name, "VS Debug") == 0);
  CHECK(g_s.power == Power::Active);
}

static void key_sends_hid_and_releases() {
  Sim s;
  s.app.on_key(0, true, s.t);
  CHECK_EQ(s.sink.kb.size(), 1u);
  CHECK_EQ(s.sink.kb[0].k0, 0x3E);  // F5
  s.adv(100);
  s.app.on_key(0, false, s.t);
  CHECK_EQ(s.sink.kb.back().k0, 0);
}

static void key_with_hold_tap_and_hold() {
  Sim s;  // K5 "Stop": tap SHIFT+F5, hold PRIMARY+SHIFT+F5
  s.key(4, 100);  // quick tap
  CHECK_EQ(s.sink.presses(), 1u);
  CHECK_EQ(s.sink.kb[0].mods, hidkeys::kModShift);

  Sim h;
  h.app.on_key(4, true, h.t);
  h.adv(450);
  CHECK_EQ(h.sink.presses(), 1u);
  CHECK_EQ(h.sink.kb[0].mods, hidkeys::kModCtrl | hidkeys::kModShift);  // PRIMARY -> CTRL on win
  h.app.on_key(4, false, h.t);
  CHECK_EQ(h.sink.kb.back().k0, 0);
}

static void encoder_rotation_and_click_send_pulses() {
  Sim s;
  s.rotate(+1);
  s.adv(50);
  CHECK_EQ(s.sink.presses(), 1u);
  CHECK_EQ(s.sink.kb[0].k0, 0x43);  // F10
  CHECK_EQ(s.sink.kb.back().k0, 0);  // released by the pulse
  s.click();
  s.adv(50);
  CHECK_EQ(s.sink.presses(), 2u);  // F11
}

static void fn_layer_switches_profile() {
  Sim s;
  s.app.on_encoder_button(true, s.t);
  s.adv(20);
  s.app.on_key(8, true, s.t);  // K9 fn = next profile
  s.adv(20);
  s.app.on_key(8, false, s.t);
  s.app.on_encoder_button(false, s.t);
  s.adv(50);
  CHECK(std::strcmp(s.app.active_profile().id, "windows") == 0);  // after vscode-debug in id order
  CHECK_EQ(s.sink.presses(), 0u);
  CHECK(std::strcmp(s.app.settings().active, "windows") == 0);
}

static void selector_changes_profile_on_release() {
  Sim s;
  s.app.on_encoder_button(true, s.t);
  s.adv(20);
  s.rotate(-1);
  CHECK(s.snap().screen == Screen::Selector);
  CHECK_EQ(s.snap().sel_count, kDefaultProfileCount);
  s.app.on_encoder_button(false, s.t);
  s.adv(20);
  g_s = s.snap();
  CHECK(g_s.screen == Screen::Home);
  CHECK(std::strcmp(s.app.active_profile().id, "vscode-debug") != 0);
  CHECK_EQ(s.sink.presses(), 0u);
}

static void no_display_long_press_opens_no_menu() {
  Sim s;
  s.app.set_display_present(false);
  s.long_press();
  CHECK(s.snap().screen == Screen::Home);  // no hidden menu
  // ...but the profile selector still works and exposes its state for the LED
  s.app.on_encoder_button(true, s.t);
  s.adv(20);
  s.rotate(+1);
  CHECK(s.app.selector_open());
  CHECK(s.app.selector_index() != s.app.active_index());
  s.app.on_encoder_button(false, s.t);
  s.adv(20);
  CHECK(!s.app.selector_open());
}

static void encoder_button_switches_profiles() {
  Sim s;
  s.app.set_encoder_button_profiles(true);
  const int start = s.app.active_index();
  s.rotate(+1);  // plain rotation still runs the profile action
  s.adv(100);    // let the press/release pulse finish
  const size_t after_rotation = s.sink.kb.size() + s.sink.consumer_log.size();
  CHECK(after_rotation > 0u);
  s.click();
  s.adv(20);
  CHECK_EQ(s.app.active_index(), (start + 1) % static_cast<int>(kDefaultProfileCount));
  CHECK_EQ(s.sink.kb.size() + s.sink.consumer_log.size(), after_rotation);  // click action did not run
  s.long_press();
  s.adv(20);
  CHECK_EQ(s.app.active_index(), start);  // long press = back
  CHECK(s.snap().screen == Screen::Home);  // no menu
  // wrap-around backwards from the first profile
  while (s.app.active_index() != 0) { s.long_press(); s.adv(20); }
  s.long_press();
  s.adv(20);
  CHECK_EQ(s.app.active_index(), static_cast<int>(kDefaultProfileCount) - 1);
  // press + rotate: no selector, no profile change
  const int before = s.app.active_index();
  s.app.on_encoder_button(true, s.t);
  s.adv(20);
  s.rotate(+1);
  s.app.on_encoder_button(false, s.t);
  s.adv(20);
  CHECK(s.snap().screen == Screen::Home);
  CHECK_EQ(s.app.active_index(), before);
  CHECK_EQ(s.sink.kb.size() + s.sink.consumer_log.size(), after_rotation);
}

static void menu_test_screen_sends_nothing() {
  Sim s;
  s.long_press();
  CHECK(s.snap().screen == Screen::Menu);
  s.rotate(+1);  // Map -> Test
  s.click();
  CHECK(s.snap().screen == Screen::Test);
  s.key(2);  // K3 "Into"
  g_s = s.snap();
  CHECK(std::strstr(g_s.test_line1, "K3") != nullptr);
  CHECK(std::strcmp(g_s.test_line2, "F11") == 0);
  CHECK_EQ(s.sink.presses(), 0u);  // nothing reached the PC
  s.long_press();                  // back to the menu
  CHECK(s.snap().screen == Screen::Menu);
  s.long_press();
  CHECK(s.snap().screen == Screen::Home);
}

static void map_screen_and_fn_layer() {
  Sim s;
  s.long_press();
  s.click();  // Map
  CHECK(s.snap().screen == Screen::Map);
  s.app.on_encoder_button(true, s.t);
  s.adv(10);
  g_s = s.snap();
  CHECK(g_s.map_fn_layer);
  CHECK(std::strcmp(g_s.map_labels[0], "Continue") == 0);
  CHECK(std::strcmp(g_s.map_fn_labels[8], "Next prof") == 0);
  s.adv(700);  // long press while on the map: stays on the map
  s.app.on_encoder_button(false, s.t);
  s.adv(10);
  CHECK(s.snap().screen == Screen::Map);
  s.click();
  CHECK(s.snap().screen == Screen::Menu);
}

static void settings_edit_changes_os_and_primary() {
  Sim s;
  s.long_press();
  s.rotate(+1);
  s.rotate(+1);  // Settings
  s.click();
  CHECK(s.snap().screen == Screen::Settings);
  s.click();     // edit row 0 (OS)
  s.rotate(+1);  // win -> mac
  CHECK(s.app.settings().os == hidkeys::HostOs::Mac);
  s.click();     // stop editing
  s.long_press();
  s.long_press();  // back to Home
  CHECK(s.snap().screen == Screen::Home);
  s.key(6);  // K7 "Palette" PRIMARY+SHIFT+P -> GUI on mac
  CHECK_EQ(s.sink.kb[0].mods, hidkeys::kModGui | hidkeys::kModShift);
  s.adv(2500);  // settings are saved after 2 s
  CHECK(s.fs.files["/settings.json"].find("\"os\":\"mac\"") != std::string::npos);
}

static void update_firmware_needs_two_clicks() {
  Sim s;
  s.long_press();
  s.rotate(+1);
  s.rotate(+1);
  s.click();  // Settings
  for (int i = 0; i < 7; ++i) s.rotate(+1);  // row 7: Update FW
  s.click();
  CHECK(!s.app.bootloader_requested());
  CHECK(std::strstr(s.snap().settings_text[7], "Sure") != nullptr);
  s.click();
  CHECK(s.app.bootloader_requested());
}

static void remote_test_blocks_hid_but_reports_events() {
  Sim s;
  s.app.set_host_connected(true);
  s.app.set_remote_test(true);
  s.key(0);
  CHECK_EQ(s.sink.presses(), 0u);
  HostEvent e;
  CHECK(s.app.pop_event(&e));
  CHECK(e.kind == HostEvent::Kind::Key && e.index == 0 && e.down);
  CHECK(s.app.pop_event(&e));
  CHECK(!e.down);
  s.app.set_remote_test(false);
  s.key(0);
  CHECK(s.sink.presses() >= 1u);
}

static void no_events_without_host() {
  Sim s;
  s.key(0);
  HostEvent e;
  CHECK(!s.app.pop_event(&e));
}

static void power_states() {
  Sim s;
  s.adv(29000);
  CHECK(s.snap().power == Power::Active);
  s.adv(2000);
  CHECK(s.snap().power == Power::Dim);
  s.adv(95000);
  CHECK(s.snap().power == Power::Off);
  s.key(0);  // any input wakes up and the action still runs
  CHECK(s.snap().power == Power::Active);
  CHECK(s.sink.presses() >= 1u);
  s.app.set_usb_suspended(true);
  s.adv(5);
  CHECK(s.snap().power == Power::Off);
}

static void deleting_active_profile_falls_back() {
  Sim s;
  char out[kMaxLineLen + 1];
  const char* req = R"({"id":1,"cmd":"delete","profile":"vscode-debug"})";
  const size_t n = s.app.protocol().handle_line(req, std::strlen(req), out, sizeof(out));
  CHECK(std::string(out, n).find("\"ok\":true") != std::string::npos);
  s.adv(5);
  CHECK(std::strcmp(s.app.active_profile().id, "vscode-debug") != 0);
  CHECK(s.app.active_profile().id[0] != '\0');
}

static void put_active_profile_reloads_it() {
  Sim s;
  std::string j = R"({"id":"vscode-debug","name":"Renamed","keys":[)";
  for (int i = 0; i < 9; ++i) j += std::string(i ? "," : "") + R"({"label":"x"})";
  j += "]}";
  const std::string req = R"({"id":1,"cmd":"put","profile":)" + j + "}";
  char out[kMaxLineLen + 1];
  s.app.protocol().handle_line(req.data(), req.size(), out, sizeof(out));
  s.adv(5);
  CHECK(std::strcmp(s.app.active_profile().name, "Renamed") == 0);
}

static void text_macro_defers_profile_switch() {
  // A seq that types and then switches profile must finish typing before switching.
  Sim s("editing");
  std::string j = R"({"id":"editing","name":"E","keys":[{"label":"m","tap":{"type":"seq","steps":[
      {"type":"text","text":"ab"},{"type":"profile","target":"next"}]}})";
  for (int i = 1; i < 9; ++i) j += R"(,{"label":"x"})";
  j += "]}";
  const std::string req = R"({"id":1,"cmd":"put","profile":)" + j + "}";
  char out[kMaxLineLen + 1];
  s.app.protocol().handle_line(req.data(), req.size(), out, sizeof(out));
  s.adv(5);
  s.key(0, 10);
  s.adv(300);
  CHECK_EQ(s.sink.presses(), 2u);  // 'a' and 'b'
  CHECK(std::strcmp(s.app.active_profile().id, "editing") != 0);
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
  remote_test_blocks_hid_but_reports_events();
  no_events_without_host();
  power_states();
  deleting_active_profile_falls_back();
  put_active_profile_reloads_it();
  text_macro_defers_profile_switch();
  return test_failures();
}
