// Unit tests for Executor and the text layouts, using a recording HidSink.
#include <cstring>
#include <string>
#include <vector>

#include "actions/executor.h"
#include "storage/profile_parser.h"
#include "test_util.h"

struct Rec : HidSink, ExecHost {
    struct Kb {
        uint8_t mods;
        uint8_t keys[6];
    };
    std::vector<Kb>       kb;
    std::vector<uint16_t> consumer_log;
    struct Ms {
        uint8_t buttons;
        int8_t  wheel, pan;
    };
    std::vector<Ms> mouse_log;
    int             switches    = 0;
    ProfileTarget   last_target = ProfileTarget::Next;
    std::string     last_id;
    int             timer_calls = 0;
    Action          last_timer;

    void keyboard(uint8_t mods, const uint8_t keys[6]) override {
        Kb report;
        report.mods = mods;
        std::memcpy(report.keys, keys, 6);
        kb.push_back(report);
    }
    void consumer(uint16_t usage) override { consumer_log.push_back(usage); }
    void mouse(uint8_t buttons, int8_t wheel, int8_t pan) override { mouse_log.push_back({buttons, wheel, pan}); }
    void switch_profile(ProfileTarget target, const char* id, size_t len) override {
        ++switches;
        last_target = target;
        last_id.assign(id ? id : "", id ? len : 0);
    }
    void timer_action(const Action& action) override {
        ++timer_calls;
        last_timer = action;
    }
};

static Profile                     g_profile;
static std::pair<uint8_t, uint8_t> S(uint8_t mods, uint8_t usage) {
    return {mods, usage};
}

static Action keys_action(const char* text) {
    Action            action;
    hidkeys::KeyCombo combo;
    CHECK(hidkeys::parse_combo(text, std::strlen(text), &combo));
    action.type  = ActionType::Keys;
    action.mods  = combo.mods;
    action.nkeys = combo.nkeys;
    std::memcpy(action.keys, combo.keys, sizeof(action.keys));
    return action;
}

static void run(Executor& executor, uint32_t from, uint32_t to) {
    for (uint32_t now_ms = from; now_ms <= to; ++now_ms)
        executor.tick(now_ms);
}

static void keys_stay_pressed_until_release() {
    Rec      recorder;
    Executor executor(recorder, recorder);
    executor.set_context(&g_profile, hidkeys::HostOs::Mac, Layout::Us);
    executor.press(0, keys_action("PRIMARY+SHIFT+P"), 0);
    CHECK_EQ(recorder.kb.size(), 1u);
    CHECK_EQ(recorder.kb[0].mods, hidkeys::kModGui | hidkeys::kModShift);  // PRIMARY -> GUI on mac
    CHECK_EQ(recorder.kb[0].keys[0], 0x13);
    executor.release(0);
    CHECK_EQ(recorder.kb.size(), 2u);
    CHECK_EQ(recorder.kb[1].mods, 0);
    CHECK_EQ(recorder.kb[1].keys[0], 0);
}

static void two_sources_are_merged() {
    Rec      recorder;
    Executor executor(recorder, recorder);
    executor.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
    executor.press(0, keys_action("A"), 0);
    executor.press(1, keys_action("CTRL+B"), 0);
    CHECK_EQ(recorder.kb.back().mods, hidkeys::kModCtrl);
    CHECK_EQ(recorder.kb.back().keys[0], 0x04);
    CHECK_EQ(recorder.kb.back().keys[1], 0x05);
    executor.release(0);
    CHECK_EQ(recorder.kb.back().keys[0], 0x05);
    CHECK_EQ(recorder.kb.back().keys[1], 0);
}

static void pulse_releases_after_delay() {
    Rec      recorder;
    Executor executor(recorder, recorder);
    executor.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
    executor.pulse(Executor::kEncoderSource, keys_action("F10"), 0);
    CHECK_EQ(recorder.kb.size(), 1u);
    executor.tick(cfg::kTapPulseMs - 1);
    CHECK_EQ(recorder.kb.size(), 1u);
    executor.tick(cfg::kTapPulseMs);
    CHECK_EQ(recorder.kb.size(), 2u);
    CHECK_EQ(recorder.kb[1].keys[0], 0);
}

static void media_and_mouse() {
    Rec      recorder;
    Executor executor(recorder, recorder);
    Action   media_action;
    media_action.type = ActionType::Media;
    media_action.code = 0xE9;
    executor.press(0, media_action, 0);
    executor.release(0);
    CHECK_EQ(recorder.consumer_log.size(), 2u);
    CHECK_EQ(recorder.consumer_log[0], 0xE9);
    CHECK_EQ(recorder.consumer_log[1], 0);

    Action scroll_action;
    scroll_action.type   = ActionType::Mouse;
    scroll_action.sub    = static_cast<uint8_t>(MouseKind::Scroll);
    scroll_action.amount = -2;
    executor.press(0, scroll_action, 0);
    CHECK_EQ(recorder.mouse_log.back().wheel, -2);

    Action click_action;
    click_action.type = ActionType::Mouse;
    click_action.sub  = static_cast<uint8_t>(MouseKind::Click);
    click_action.code = kMouseLeft;
    executor.press(1, click_action, 0);
    CHECK_EQ(recorder.mouse_log.back().buttons, kMouseLeft);
    executor.release(1);
    CHECK_EQ(recorder.mouse_log.back().buttons, 0);
}

static void profile_switch_is_forwarded() {
    Rec      recorder;
    Executor executor(recorder, recorder);
    executor.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
    Action action;
    action.type = ActionType::Profile;
    action.sub  = static_cast<uint8_t>(ProfileTarget::Next);
    executor.press(0, action, 0);
    CHECK_EQ(recorder.switches, 1);
    CHECK(recorder.last_target == ProfileTarget::Next);
}

static void timer_action_is_forwarded() {
    Rec      recorder;
    Executor executor(recorder, recorder);
    executor.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
    Action action;
    action.type = ActionType::Timer;
    action.sub  = 1;
    action.code = 300;
    executor.press(0, action, 0);
    CHECK_EQ(recorder.timer_calls, 1);
    CHECK_EQ(recorder.last_timer.code, 300);
}

// Collect the usages typed (press events) by a text macro.
static std::vector<std::pair<uint8_t, uint8_t>> typed(Layout layout, const char* text) {
    std::string json =
        std::string(R"({"id":"t","name":"T","keys":[{"label":"a","tap":{"type":"text","text":")") + text + R"("}})";
    for (int key_index = 1; key_index < 9; ++key_index)
        json += R"(,{"label":"x"})";
    json += "]}";
    ParseError parse_error;
    CHECK(parse_profile(json.data(), json.size(), &g_profile, &parse_error));

    Rec      recorder;
    Executor executor(recorder, recorder);
    executor.set_context(&g_profile, hidkeys::HostOs::Win, layout);
    executor.press(0, g_profile.keys[0].tap, 0);
    run(executor, 0, 2000);
    CHECK(!executor.busy());
    std::vector<std::pair<uint8_t, uint8_t>> out;
    for (const auto& report : recorder.kb) {
        if (report.keys[0] != 0) out.push_back({report.mods, report.keys[0]});
    }
    return out;
}

static void text_us() {
    auto typed_reports = typed(Layout::Us, "Hi!");
    CHECK_EQ(typed_reports.size(), 3u);
    CHECK(typed_reports[0] == S(0x02, 0x0B));  // Shift+H
    CHECK(typed_reports[1] == S(0x00, 0x0C));  // i
    CHECK(typed_reports[2] == S(0x02, 0x1E));  // Shift+1
}

static void text_italian_windows() {
    auto typed_reports = typed(Layout::ItWin, "a@\\\\\\\"è&") /* JSON: a@\\\"è& */;
    CHECK_EQ(typed_reports.size(), 6u);
    CHECK(typed_reports[0] == S(0x00, 0x04));
    CHECK(typed_reports[1] == S(kModAltGr, 0x33));  // AltGr+ò
    CHECK(typed_reports[2] == S(0x00, 0x35));       // key left of 1
    CHECK(typed_reports[3] == S(0x02, 0x1F));       // Shift+2
    CHECK(typed_reports[4] == S(0x00, 0x2F));       // è
    CHECK(typed_reports[5] == S(0x02, 0x23));       // Shift+6 = &
}

static void text_skips_untypeable_characters() {
    // The backslash needs a key we have not verified on the Italian Mac layout, so it is skipped.
    auto typed_reports = typed(Layout::ItMac, "a\\\\b");  // JSON for a\b
    CHECK_EQ(typed_reports.size(), 2u);
}

static void italian_mac_option_symbols() {
    // @ # [ ] { }: Option (0x04) on ò à è + ; the braces add Shift.
    auto typed_reports = typed(Layout::ItMac, "@#[]{}");
    CHECK_EQ(typed_reports.size(), 6u);
    CHECK(typed_reports[0] == S(0x04, 0x33));
    CHECK(typed_reports[1] == S(0x04, 0x34));
    CHECK(typed_reports[2] == S(0x04, 0x2F));
    CHECK(typed_reports[3] == S(0x04, 0x30));
    CHECK(typed_reports[4] == S(0x06, 0x2F));
    CHECK(typed_reports[5] == S(0x06, 0x30));
}

static void seq_runs_steps_in_order_with_delay() {
    const char* json = R"({"id":"t","name":"T","keys":[{"label":"a","tap":{"type":"seq","steps":[
     {"type":"keys","keys":"CTRL+A"},{"type":"delay","ms":100},{"type":"keys","keys":"B"}]}},
     {"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"}]})";
    ParseError  parse_error;
    CHECK(parse_profile(json, std::strlen(json), &g_profile, &parse_error));
    Rec      recorder;
    Executor executor(recorder, recorder);
    executor.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
    executor.press(0, g_profile.keys[0].tap, 0);
    executor.release(0);  // releasing the physical key must not stop the macro
    run(executor, 0, 60);
    CHECK(executor.busy());  // still inside the 100 ms delay
    size_t presses = 0;
    for (const auto& report : recorder.kb)
        presses += report.keys[0] != 0;
    CHECK_EQ(presses, 1u);
    run(executor, 61, 400);
    CHECK(!executor.busy());
    presses = 0;
    for (const auto& report : recorder.kb)
        presses += report.keys[0] != 0;
    CHECK_EQ(presses, 2u);
}

static void second_macro_is_ignored_while_busy() {
    Rec      recorder;
    Executor executor(recorder, recorder);
    executor.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
    Action action = g_profile.keys[0].tap;  // the seq from the previous test
    executor.press(0, action, 0);
    CHECK(executor.busy());
    const size_t before = recorder.kb.size();
    executor.press(1, action, 1);
    run(executor, 1, 400);
    CHECK(!executor.busy());
    CHECK(recorder.kb.size() > before);  // first macro produced output; no crash from the second
}

static void release_all_clears_everything() {
    Rec      recorder;
    Executor executor(recorder, recorder);
    executor.set_context(&g_profile, hidkeys::HostOs::Win, Layout::Us);
    executor.press(0, keys_action("A"), 0);
    executor.release_all();
    CHECK_EQ(recorder.kb.back().keys[0], 0);
    CHECK_EQ(recorder.kb.back().mods, 0);
}

int main() {
    keys_stay_pressed_until_release();
    two_sources_are_merged();
    pulse_releases_after_delay();
    media_and_mouse();
    profile_switch_is_forwarded();
    timer_action_is_forwarded();
    text_us();
    text_italian_windows();
    text_skips_untypeable_characters();
    italian_mac_option_symbols();
    seq_runs_steps_in_order_with_delay();
    second_macro_is_ignored_while_busy();
    release_all_clears_everything();
    return test_failures();
}
