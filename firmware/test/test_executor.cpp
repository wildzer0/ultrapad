// Unit tests for Executor and the text layouts, using a recording HidSink.
#include <cstring>
#include <string>
#include <vector>

#include "actions/executor.h"
#include "storage/profile_parser.h"
#include "test_util.h"

struct Rec : HidSink, ExecHost {
  struct Kb { uint8_t mods; uint8_t keys[6]; };
  std::vector<Kb> kb;
  std::vector<uint16_t> consumer_log;
  struct Ms { uint8_t b; int8_t wheel, pan; };
  std::vector<Ms> mouse_log;
  int switches = 0;
  ProfileTarget last_target = ProfileTarget::Next;
  std::string last_id;

  void keyboard(uint8_t mods, const uint8_t keys[6]) override {
    Kb k;
    k.mods = mods;
    std::memcpy(k.keys, keys, 6);
    kb.push_back(k);
  }
  void consumer(uint16_t u) override { consumer_log.push_back(u); }
  void mouse(uint8_t b, int8_t w, int8_t p) override { mouse_log.push_back({b, w, p}); }
  void switch_profile(ProfileTarget t, const char* id, size_t len) override {
    ++switches;
    last_target = t;
    last_id.assign(id ? id : "", id ? len : 0);
  }
};

static Profile g_profile;
static std::pair<uint8_t, uint8_t> S(uint8_t mods, uint8_t usage) { return {mods, usage}; }

static Action keys_action(const char* s) {
  Action a;
  hidkeys::KeyCombo kc;
  CHECK(hidkeys::parse_combo(s, std::strlen(s), &kc));
  a.type = ActionType::Keys;
  a.mods = kc.mods;
  a.nkeys = kc.nkeys;
  std::memcpy(a.keys, kc.keys, sizeof(a.keys));
  return a;
}

static void run(Executor& ex, uint32_t from, uint32_t to) {
  for (uint32_t t = from; t <= to; ++t) ex.tick(t);
}

static void keys_stay_pressed_until_release() {
  Rec r;
  Executor ex(r, r);
  ex.set_context(&g_profile, hidkeys::HostOs::Mac, Layout::Us);
  ex.press(0, keys_action("PRIMARY+SHIFT+P"), 0);
  CHECK_EQ(r.kb.size(), 1u);
  CHECK_EQ(r.kb[0].mods, hidkeys::kModGui | hidkeys::kModShift);  // PRIMARY -> GUI on mac
  CHECK_EQ(r.kb[0].keys[0], 0x13);
  ex.release(0);
  CHECK_EQ(r.kb.size(), 2u);
  CHECK_EQ(r.kb[1].mods, 0);
  CHECK_EQ(r.kb[1].keys[0], 0);
}

static void two_sources_are_merged() {
  Rec r;
  Executor ex(r, r);
  ex.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
  ex.press(0, keys_action("A"), 0);
  ex.press(1, keys_action("CTRL+B"), 0);
  CHECK_EQ(r.kb.back().mods, hidkeys::kModCtrl);
  CHECK_EQ(r.kb.back().keys[0], 0x04);
  CHECK_EQ(r.kb.back().keys[1], 0x05);
  ex.release(0);
  CHECK_EQ(r.kb.back().keys[0], 0x05);
  CHECK_EQ(r.kb.back().keys[1], 0);
}

static void pulse_releases_after_delay() {
  Rec r;
  Executor ex(r, r);
  ex.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
  ex.pulse(Executor::kEncoderSource, keys_action("F10"), 0);
  CHECK_EQ(r.kb.size(), 1u);
  ex.tick(cfg::kTapPulseMs - 1);
  CHECK_EQ(r.kb.size(), 1u);
  ex.tick(cfg::kTapPulseMs);
  CHECK_EQ(r.kb.size(), 2u);
  CHECK_EQ(r.kb[1].keys[0], 0);
}

static void media_and_mouse() {
  Rec r;
  Executor ex(r, r);
  Action m;
  m.type = ActionType::Media;
  m.code = 0xE9;
  ex.press(0, m, 0);
  ex.release(0);
  CHECK_EQ(r.consumer_log.size(), 2u);
  CHECK_EQ(r.consumer_log[0], 0xE9);
  CHECK_EQ(r.consumer_log[1], 0);

  Action s;
  s.type = ActionType::Mouse;
  s.sub = static_cast<uint8_t>(MouseKind::Scroll);
  s.amount = -2;
  ex.press(0, s, 0);
  CHECK_EQ(r.mouse_log.back().wheel, -2);

  Action c;
  c.type = ActionType::Mouse;
  c.sub = static_cast<uint8_t>(MouseKind::Click);
  c.code = kMouseLeft;
  ex.press(1, c, 0);
  CHECK_EQ(r.mouse_log.back().b, kMouseLeft);
  ex.release(1);
  CHECK_EQ(r.mouse_log.back().b, 0);
}

static void profile_switch_is_forwarded() {
  Rec r;
  Executor ex(r, r);
  ex.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
  Action a;
  a.type = ActionType::Profile;
  a.sub = static_cast<uint8_t>(ProfileTarget::Next);
  ex.press(0, a, 0);
  CHECK_EQ(r.switches, 1);
  CHECK(r.last_target == ProfileTarget::Next);
}

// Collect the usages typed (press events) by a text macro.
static std::vector<std::pair<uint8_t, uint8_t>> typed(Layout layout, const char* text) {
  std::string json = std::string(R"({"id":"t","name":"T","keys":[{"label":"a","tap":{"type":"text","text":")") +
                     text + R"("}})";
  for (int i = 1; i < 9; ++i) json += R"(,{"label":"x"})";
  json += "]}";
  ParseError e;
  CHECK(parse_profile(json.data(), json.size(), &g_profile, &e));

  Rec r;
  Executor ex(r, r);
  ex.set_context(&g_profile, hidkeys::HostOs::Win, layout);
  ex.press(0, g_profile.keys[0].tap, 0);
  run(ex, 0, 2000);
  CHECK(!ex.busy());
  std::vector<std::pair<uint8_t, uint8_t>> out;
  for (const auto& k : r.kb) {
    if (k.keys[0] != 0) out.push_back({k.mods, k.keys[0]});
  }
  return out;
}

static void text_us() {
  auto t = typed(Layout::Us, "Hi!");
  CHECK_EQ(t.size(), 3u);
  CHECK(t[0] == S(0x02, 0x0B));  // Shift+H
  CHECK(t[1] == S(0x00, 0x0C));  // i
  CHECK(t[2] == S(0x02, 0x1E));  // Shift+1
}

static void text_italian_windows() {
  auto t = typed(Layout::ItWin, "a@\\\\\\\"è&")  /* JSON: a@\\\"è& */;
  CHECK_EQ(t.size(), 6u);
  CHECK(t[0] == S(0x00, 0x04));
  CHECK(t[1] == S(kModAltGr, 0x33));  // AltGr+ò
  CHECK(t[2] == S(0x00, 0x35));       // key left of 1
  CHECK(t[3] == S(0x02, 0x1F));       // Shift+2
  CHECK(t[4] == S(0x00, 0x2F));       // è
  CHECK(t[5] == S(0x02, 0x23));       // Shift+6 = &
}

static void text_skips_untypeable_characters() {
  auto t = typed(Layout::ItMac, "a@b");  // '@' not mapped on it-mac (yet)
  CHECK_EQ(t.size(), 2u);
}

static void seq_runs_steps_in_order_with_delay() {
  const char* json = R"({"id":"t","name":"T","keys":[{"label":"a","tap":{"type":"seq","steps":[
     {"type":"keys","keys":"CTRL+A"},{"type":"delay","ms":100},{"type":"keys","keys":"B"}]}},
     {"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"}]})";
  ParseError e;
  CHECK(parse_profile(json, std::strlen(json), &g_profile, &e));
  Rec r;
  Executor ex(r, r);
  ex.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
  ex.press(0, g_profile.keys[0].tap, 0);
  ex.release(0);  // releasing the physical key must not stop the macro
  run(ex, 0, 60);
  CHECK(ex.busy());  // still inside the 100 ms delay
  size_t presses = 0;
  for (const auto& k : r.kb) presses += k.keys[0] != 0;
  CHECK_EQ(presses, 1u);
  run(ex, 61, 400);
  CHECK(!ex.busy());
  presses = 0;
  for (const auto& k : r.kb) presses += k.keys[0] != 0;
  CHECK_EQ(presses, 2u);
}

static void second_macro_is_ignored_while_busy() {
  Rec r;
  Executor ex(r, r);
  ex.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
  Action a = g_profile.keys[0].tap;  // the seq from the previous test
  ex.press(0, a, 0);
  CHECK(ex.busy());
  const size_t before = r.kb.size();
  ex.press(1, a, 1);
  run(ex, 1, 400);
  CHECK(!ex.busy());
  CHECK(r.kb.size() > before);  // first macro produced output; no crash from the second
}

static void release_all_clears_everything() {
  Rec r;
  Executor ex(r, r);
  ex.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
  ex.press(0, keys_action("A"), 0);
  ex.release_all();
  CHECK_EQ(r.kb.back().keys[0], 0);
  CHECK_EQ(r.kb.back().mods, 0);
}

int main() {
  keys_stay_pressed_until_release();
  two_sources_are_merged();
  pulse_releases_after_delay();
  media_and_mouse();
  profile_switch_is_forwarded();
  text_us();
  text_italian_windows();
  text_skips_untypeable_characters();
  seq_runs_steps_in_order_with_delay();
  second_macro_is_ignored_while_busy();
  release_all_clears_everything();
  return test_failures();
}
