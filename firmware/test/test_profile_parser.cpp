// Unit tests for the profile parser/validator, including every file in profiles/.
#include <dirent.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "storage/profile_parser.h"
#include "test_util.h"

static Profile g_profile;  // large: keep off the stack

static bool parse_str(const char* json_text, ParseError* parse_error = nullptr) {
    ParseError local;
    return parse_profile(json_text, std::strlen(json_text), &g_profile, parse_error ? parse_error : &local);
}

// 9 minimal keys, to build test profiles quickly.
static std::string keys9(const std::string& first = R"({"label":"A"})") {
    std::string keys_json = "[" + first;
    for (int key_index = 1; key_index < 9; ++key_index)
        keys_json += R"(,{"label":"x"})";
    return keys_json + "]";
}
static std::string profile_with(const std::string& first_key) {
    return R"({"id":"t","name":"T","keys":)" + keys9(first_key) + "}";
}

static void minimal_profile_is_valid() {
    ParseError parse_error;
    CHECK(parse_str(profile_with(R"({"label":"A"})").c_str(), &parse_error));
    CHECK_EQ(g_profile.keys[0].tap.type == ActionType::None, true);
    CHECK(std::strcmp(g_profile.id, "t") == 0);
}

static void keys_action_is_parsed() {
    CHECK(parse_str(profile_with(R"({"label":"A","tap":{"type":"keys","keys":"PRIMARY+SHIFT+P"}})").c_str()));
    const Action& action = g_profile.keys[0].tap;
    CHECK(action.type == ActionType::Keys);
    CHECK_EQ(action.mods, hidkeys::kModPrimary | hidkeys::kModShift);
    CHECK_EQ(action.keys[0], 0x13);
}

// Optional names for the non-tap actions of a key ("hold_label", "tap2_label", "tap3_label", "fn_label").
static void slot_labels() {
    const std::string labelled = R"({"label":"Line","tap":{"type":"keys","keys":"L"},
      "hold":{"type":"keys","keys":"R"},"hold_label":"Rect","tap2":{"type":"keys","keys":"C"},"tap2_label":"Circle",
      "fn":{"type":"keys","keys":"T"},"fn_label":"Trim"})";
    CHECK(parse_str(profile_with(labelled).c_str()));
    CHECK(std::strcmp(g_profile.keys[0].hold_label, "Rect") == 0);
    CHECK(std::strcmp(g_profile.keys[0].tap2_label, "Circle") == 0);
    CHECK(std::strcmp(g_profile.keys[0].fn_label, "Trim") == 0);
    CHECK_EQ(g_profile.keys[0].tap3_label[0], '\0');  // not given: empty
    CHECK(!parse_str(profile_with(R"({"label":"A","hold_label":"far too long for a label"})").c_str()));
}

// "trigger": "press" (default) or "release" is a field of the profile (proto 15).
static void trigger_field() {
    ParseError  parse_error;
    std::string json = profile_with(R"({"label":"A"})");
    CHECK(parse_str(json.c_str(), &parse_error));
    CHECK(!g_profile.trigger_release);  // default: press
    json.insert(json.find('{') + 1, "\"trigger\":\"release\",");
    CHECK(parse_str(json.c_str()));
    CHECK(g_profile.trigger_release);
    std::string press = profile_with(R"({"label":"A"})");
    press.insert(press.find('{') + 1, "\"trigger\":\"press\",");
    CHECK(parse_str(press.c_str()));
    CHECK(!g_profile.trigger_release);
    std::string bad = profile_with(R"({"label":"A"})");
    bad.insert(bad.find('{') + 1, "\"trigger\":\"sometimes\",");
    CHECK(!parse_str(bad.c_str()));
}

static void text_and_seq() {
    const std::string keys_json = R"({"label":"A","tap":{"type":"seq","steps":[
      {"type":"keys","keys":"CTRL+A"},{"type":"delay","ms":100},{"type":"text","text":"héllo\n"}]}})";
    CHECK(parse_str(profile_with(keys_json).c_str()));
    const Action& action = g_profile.keys[0].tap;
    CHECK(action.type == ActionType::Seq);
    CHECK_EQ(action.len, 3);
    CHECK(g_profile.steps[action.off + 1].type == ActionType::Delay);
    CHECK_EQ(g_profile.steps[action.off + 1].amount, 100);
    const Action& step = g_profile.steps[action.off + 2];
    CHECK(step.type == ActionType::Text);
    CHECK_EQ(step.len, 7);  // "héllo\n": é is 2 bytes in UTF-8
}

static void other_types() {
    const std::string keys_json = R"({"label":"A","tap":{"type":"media","code":"MUTE"},
      "hold":{"type":"mouse","scroll":-3},"fn":{"type":"profile","target":"media"}})";
    CHECK(parse_str(profile_with(keys_json).c_str()));
    CHECK_EQ(g_profile.keys[0].tap.code, 0xE2);
    CHECK_EQ(g_profile.keys[0].hold.amount, -3);
    CHECK(g_profile.keys[0].fn.sub == static_cast<uint8_t>(ProfileTarget::ById));
    CHECK_EQ(g_profile.keys[0].fn.len, 5);
}

static void timer_actions() {
    CHECK(parse_str(profile_with(R"({"label":"T","tap":{"type":"timer","op":"toggle"}})").c_str()));
    Action action = g_profile.keys[0].tap;
    CHECK(action.type == ActionType::Timer);
    CHECK_EQ(action.sub, 0);
    CHECK_EQ(action.amount, 0);
    CHECK_EQ(action.code, 0);

    CHECK(parse_str(profile_with(R"({"label":"T","tap":{"type":"timer","op":"start","seconds":300}})").c_str()));
    action = g_profile.keys[0].tap;
    CHECK_EQ(action.sub, 1);
    CHECK_EQ(action.code, 300);

    CHECK(parse_str(profile_with(R"({"label":"T","hold":{"type":"timer","op":"reset"},
        "tap":{"type":"timer","op":"start","mode":"pomodoro"}})")
                        .c_str()));
    CHECK_EQ(g_profile.keys[0].tap.amount, 1);
    CHECK_EQ(g_profile.keys[0].hold.sub, 3);

    // valid inside a seq as well
    CHECK(parse_str(
        profile_with(
            R"({"label":"T","tap":{"type":"seq","steps":[{"type":"timer","op":"pause"},{"type":"keys","keys":"A"}]}})")
            .c_str()));
}

static void timer_errors() {
    ParseError parse_error;
    CHECK(!parse_str(profile_with(R"({"label":"T","tap":{"type":"timer","op":"stop"}})").c_str(), &parse_error));
    CHECK(std::strstr(parse_error.path, "op") != nullptr);
    CHECK(!parse_str(profile_with(R"({"label":"T","tap":{"type":"timer"}})").c_str()));
    CHECK(!parse_str(profile_with(R"({"label":"T","tap":{"type":"timer","op":"start","seconds":0}})").c_str()));
    CHECK(!parse_str(profile_with(R"({"label":"T","tap":{"type":"timer","op":"start","seconds":43201}})").c_str()));
    CHECK(!parse_str(profile_with(R"({"label":"T","tap":{"type":"timer","op":"start","mode":"zen"}})").c_str()));
    CHECK(!parse_str(
        profile_with(R"({"label":"T","tap":{"type":"timer","op":"start","mode":"pomodoro","seconds":60}})").c_str()));
}

static void tap2_tap3_and_combos() {
    const std::string first_key = R"({"label":"A","tap":{"type":"keys","keys":"A"},
        "tap2":{"type":"keys","keys":"B"},"tap3":{"type":"text","text":"abc"}})";
    const std::string json      = R"({"id":"t","name":"T","keys":)" + keys9(first_key) + R"(,
        "combos":[{"keys":[1,2],"action":{"type":"media","code":"MUTE"}},
                  {"keys":[9,3],"action":{"type":"seq","steps":[{"type":"keys","keys":"A"},{"type":"delay","ms":10}]}}]})";
    CHECK(parse_str(json.c_str()));
    CHECK(g_profile.keys[0].tap2.type == ActionType::Keys);
    CHECK(g_profile.keys[0].tap3.type == ActionType::Text);
    CHECK(g_profile.keys[1].tap2.type == ActionType::None);
    CHECK_EQ(g_profile.ncombos, 2);
    CHECK_EQ(g_profile.combos[0].key_a, 0);
    CHECK_EQ(g_profile.combos[0].key_b, 1);
    CHECK(g_profile.combos[0].action.type == ActionType::Media);
    CHECK_EQ(g_profile.combos[1].key_a, 8);
    CHECK_EQ(g_profile.combos[1].key_b, 2);
    CHECK(g_profile.combos[1].action.type == ActionType::Seq);

    CHECK(parse_str(profile_with(R"({"label":"A"})").c_str()));  // no combos: none
    CHECK_EQ(g_profile.ncombos, 0);
}

static void combo_errors() {
    auto with_combos = [](const char* combos) {
        return std::string(R"({"id":"t","name":"T","keys":)") + keys9() + R"(,"combos":)" + combos + "}";
    };
    ParseError parse_error;
    CHECK(!parse_str(with_combos(R"({})").c_str(), &parse_error));
    CHECK(!parse_str(with_combos(R"([{"keys":[1],"action":{"type":"none"}}])").c_str(), &parse_error));
    CHECK(std::strstr(parse_error.path, "combos[0].keys") != nullptr);
    CHECK(!parse_str(with_combos(R"([{"keys":[1,1],"action":{"type":"none"}}])").c_str()));
    CHECK(!parse_str(with_combos(R"([{"keys":[0,2],"action":{"type":"none"}}])").c_str()));
    CHECK(!parse_str(with_combos(R"([{"keys":[1,10],"action":{"type":"none"}}])").c_str()));
    CHECK(!parse_str(with_combos(R"([{"keys":[1,2]}])").c_str()));
    CHECK(!parse_str(with_combos(R"([{"keys":[1,2],"action":{"type":"keys","keys":"A"}},
                                    {"keys":[2,1],"action":{"type":"keys","keys":"B"}}])")
                         .c_str(),
                     &parse_error));  // the same pair twice, in the other order
    CHECK(std::strstr(parse_error.path, "combos[1].keys") != nullptr);
    std::string seven = "[";
    for (int combo = 0; combo < 7; ++combo)
        seven += std::string(combo ? "," : "") + R"({"keys":[1,2],"action":{"type":"none"}})";
    CHECK(!parse_str(with_combos((seven + "]").c_str()).c_str()));
}

static void seq_repeat_and_loop() {
    auto seq_with = [](const char* extra) {
        return profile_with(std::string(R"({"label":"S","tap":{"type":"seq",)") + extra +
                            R"("steps":[{"type":"keys","keys":"A"}]}})");
    };
    CHECK(parse_str(seq_with("").c_str()));
    CHECK_EQ(g_profile.keys[0].tap.amount, 1);
    CHECK_EQ(g_profile.keys[0].tap.sub, 0);
    CHECK(parse_str(seq_with(R"("repeat":5,)").c_str()));
    CHECK_EQ(g_profile.keys[0].tap.amount, 5);
    CHECK(parse_str(seq_with(R"("loop":"toggle",)").c_str()));
    CHECK_EQ(g_profile.keys[0].tap.sub, 1);
    CHECK(parse_str(seq_with(R"("loop":"held",)").c_str()));
    CHECK_EQ(g_profile.keys[0].tap.sub, 2);
    ParseError parse_error;
    CHECK(!parse_str(seq_with(R"("repeat":0,)").c_str(), &parse_error));
    CHECK(std::strstr(parse_error.path, "repeat") != nullptr);
    CHECK(!parse_str(seq_with(R"("repeat":256,)").c_str()));
    CHECK(!parse_str(seq_with(R"("loop":"forever",)").c_str()));
    CHECK(!parse_str(seq_with(R"("repeat":2,"loop":"held",)").c_str()));
}

static void longer_sequences_are_allowed() {
    std::string steps = "[";
    for (int step = 0; step < 24; ++step)
        steps += std::string(step ? "," : "") + R"({"type":"keys","keys":"A"})";
    CHECK(parse_str(profile_with(R"({"label":"S","tap":{"type":"seq","steps":)" + steps + "]}}").c_str()));
    CHECK_EQ(g_profile.keys[0].tap.len, 24);
    steps += R"(,{"type":"keys","keys":"A"})";
    CHECK(!parse_str(profile_with(R"({"label":"S","tap":{"type":"seq","steps":)" + steps + "]}}").c_str()));
    // several sequences share 64 steps per profile
    std::string three = "[";
    for (int step = 0; step < 24; ++step)
        three += std::string(step ? "," : "") + R"({"type":"keys","keys":"A"})";
    three += "]";
    std::string json = R"({"id":"t","name":"T","keys":[)";
    for (int key = 0; key < 9; ++key)
        json += std::string(key ? "," : "") + R"({"label":"k","tap":{"type":"seq","steps":)" + three + "}}";
    json += "]}";
    CHECK(!parse_str(json.c_str()));  // 9 x 24 = 216 steps > 64
}

static void custom_icons_and_key_colors() {
    CHECK(parse_str(R"({"id":"t","name":"T","icon":"custom:my-logo_1","color":"#112233","keys":[
        {"label":"A","icon":"star","color":"#FF8800"},
        {"label":"B","icon":"custom:pic"},{"label":"C","color":"#00ff00"},
        {"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"},{"label":"x"}]})"));
    CHECK_EQ(g_profile.icon, kIconCustom);
    CHECK(std::strcmp(g_profile.icon_id, "my-logo_1") == 0);
    CHECK_EQ(g_profile.keys[0].icon, icon_from_name("star", 4));
    CHECK(g_profile.keys[0].has_color);
    CHECK_EQ(g_profile.keys[0].color, 0xFF8800u);
    CHECK_EQ(g_profile.keys[1].icon, kIconCustom);
    CHECK(std::strcmp(g_profile.keys[1].icon_id, "pic") == 0);
    CHECK(!g_profile.keys[1].has_color);
    CHECK_EQ(g_profile.keys[2].icon, kIconNone);
    CHECK_EQ(g_profile.keys[2].color, 0x00FF00u);
    CHECK_EQ(g_profile.keys[3].icon, kIconNone);
    CHECK(!g_profile.keys[3].has_color);

    // built-in profile icon still works and leaves no custom id
    CHECK(parse_str((std::string(R"({"id":"t","name":"T","icon":"bug","keys":)") + keys9() + "}").c_str()));
    CHECK_EQ(g_profile.icon, icon_from_name("bug", 3));
    CHECK(g_profile.icon_id[0] == '\0');
}

static void icon_and_color_errors() {
    auto       key_with = [](const char* extra) { return profile_with(std::string(R"({"label":"A",)") + extra + "}"); };
    ParseError parse_error;
    CHECK(!parse_str(key_with(R"("icon":"nope")").c_str(), &parse_error));
    CHECK(std::strstr(parse_error.path, "icon") != nullptr);
    CHECK(!parse_str(key_with(R"("icon":"custom:")").c_str()));
    CHECK(!parse_str(key_with(R"("icon":"custom:UPPER")").c_str()));
    CHECK(!parse_str(key_with(R"("icon":"custom:thirteen_char")").c_str()));
    CHECK(!parse_str(key_with(R"("color":"red")").c_str(), &parse_error));
    CHECK(std::strstr(parse_error.path, "keys[0].color") != nullptr);
    CHECK(!parse_str(R"({"id":"t","name":"T","icon":"custom:A b","keys":[]})"));
}

static void error_paths() {
    ParseError parse_error;
    CHECK(!parse_str(profile_with(R"({"label":"A","tap":{"type":"keys","keys":"NOPE"}})").c_str(), &parse_error));
    CHECK(std::strcmp(parse_error.path, "keys[0].tap.keys") == 0);

    CHECK(!parse_str(R"({"id":"t","name":"T","keys":[]})", &parse_error));
    CHECK(std::strcmp(parse_error.path, "keys") == 0);

    CHECK(!parse_str(R"({"id":"BAD ID","name":"T","keys":[]})", &parse_error));
    CHECK(std::strcmp(parse_error.path, "id") == 0);

    CHECK(!parse_str(R"({"name":"T","keys":[]})", &parse_error));
    CHECK(std::strcmp(parse_error.path, "id") == 0);

    CHECK(!parse_str("not json", &parse_error));

    CHECK(!parse_str(profile_with(R"({"label":"ThisIsTooLongForALabel"})").c_str(), &parse_error));
    CHECK(std::strcmp(parse_error.path, "keys[0].label") == 0);

    CHECK(!parse_str(profile_with(R"({"label":"A","tap":{"type":"delay","ms":5}})").c_str(), &parse_error));
    CHECK(!parse_str(
        profile_with(R"({"label":"A","tap":{"type":"seq","steps":[{"type":"seq","steps":[{"type":"none"}]}]}})")
            .c_str(),
        &parse_error));
    CHECK(!parse_str(profile_with(R"({"label":"A","tap":{"type":"mouse"}})").c_str(), &parse_error));
    CHECK(!parse_str(profile_with(R"({"label":"A","tap":{"type":"media","code":"NOPE"}})").c_str(), &parse_error));
    CHECK(!parse_str(R"({"id":"t","name":"T","icon":"nope","keys":[]})", &parse_error));
    CHECK(std::strcmp(parse_error.path, "icon") == 0);
    CHECK(!parse_str(R"({"id":"t","name":"T","color":"red","keys":[]})", &parse_error));
}

static void pool_overflow_is_reported() {
    // 5 texts of 120 chars = 600 bytes > 512-byte pool.
    std::string txt(120, 'a');
    std::string keys_json = "[";
    for (int key_index = 0; key_index < 9; ++key_index) {
        if (key_index) keys_json += ",";
        keys_json += R"({"label":"x","tap":{"type":"text","text":")" + txt + R"("}})";
    }
    keys_json += "]";
    ParseError parse_error;
    CHECK(!parse_str((R"({"id":"t","name":"T","keys":)" + keys_json + "}").c_str(), &parse_error));
    CHECK(std::strstr(parse_error.msg, "pool") != nullptr);
}

// Every .json file of `folder` (under the repository) must be accepted by the firmware parser. Returns how many.
static int parse_folder(const char* folder) {
    const std::string dir       = std::string(REPO_DIR) + "/" + folder;
    DIR*              directory = opendir(dir.c_str());
    CHECK(directory != nullptr);
    if (!directory) return 0;
    int count = 0;
    while (dirent* ent = readdir(directory)) {
        const std::string name = ent->d_name;
        if (name.size() < 6 || name.substr(name.size() - 5) != ".json") continue;
        std::string text;
        FILE*       file = std::fopen((dir + "/" + name).c_str(), "rb");
        CHECK(file != nullptr);
        if (!file) continue;
        char   buf[512];
        size_t bytes_read;
        while ((bytes_read = std::fread(buf, 1, sizeof(buf), file)) > 0)
            text.append(buf, bytes_read);
        std::fclose(file);
        ParseError parse_error;
        const bool ok = parse_profile(text.data(), text.size(), &g_profile, &parse_error);
        if (!ok) std::printf("profile %s: %s: %s\n", name.c_str(), parse_error.path, parse_error.msg);
        CHECK(ok);
        ++count;
    }
    closedir(directory);
    return count;
}

static void shipped_profiles_are_valid() {
    CHECK(parse_folder("profiles") >= 5);          // installed at first boot
    CHECK(parse_folder("profiles/library") >= 5);  // offered by the web app
}

int main() {
    minimal_profile_is_valid();
    keys_action_is_parsed();
    slot_labels();
    trigger_field();
    text_and_seq();
    other_types();
    timer_actions();
    tap2_tap3_and_combos();
    combo_errors();
    seq_repeat_and_loop();
    longer_sequences_are_allowed();
    custom_icons_and_key_colors();
    icon_and_color_errors();
    timer_errors();
    error_paths();
    pool_overflow_is_reported();
    shipped_profiles_are_valid();
    return test_failures();
}
