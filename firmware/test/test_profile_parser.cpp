// Unit tests for the profile parser/validator, including every file in profiles/.
#include <dirent.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "storage/profile_parser.h"
#include "test_util.h"

static Profile g_profile;  // large: keep off the stack

static bool parse_str(const char* s, ParseError* e = nullptr) {
  ParseError local;
  return parse_profile(s, std::strlen(s), &g_profile, e ? e : &local);
}

// 9 minimal keys, to build test profiles quickly.
static std::string keys9(const std::string& first = R"({"label":"A"})") {
  std::string k = "[" + first;
  for (int i = 1; i < 9; ++i) k += R"(,{"label":"x"})";
  return k + "]";
}
static std::string profile_with(const std::string& first_key) {
  return R"({"id":"t","name":"T","keys":)" + keys9(first_key) + "}";
}

static void minimal_profile_is_valid() {
  ParseError e;
  CHECK(parse_str(profile_with(R"({"label":"A"})").c_str(), &e));
  CHECK_EQ(g_profile.keys[0].tap.type == ActionType::None, true);
  CHECK(std::strcmp(g_profile.id, "t") == 0);
}

static void keys_action_is_parsed() {
  CHECK(parse_str(profile_with(R"({"label":"A","tap":{"type":"keys","keys":"PRIMARY+SHIFT+P"}})").c_str()));
  const Action& a = g_profile.keys[0].tap;
  CHECK(a.type == ActionType::Keys);
  CHECK_EQ(a.mods, hidkeys::kModPrimary | hidkeys::kModShift);
  CHECK_EQ(a.keys[0], 0x13);
}

static void text_and_seq() {
  const std::string k = R"({"label":"A","tap":{"type":"seq","steps":[
      {"type":"keys","keys":"CTRL+A"},{"type":"delay","ms":100},{"type":"text","text":"héllo\n"}]}})";
  CHECK(parse_str(profile_with(k).c_str()));
  const Action& a = g_profile.keys[0].tap;
  CHECK(a.type == ActionType::Seq);
  CHECK_EQ(a.len, 3);
  CHECK(g_profile.steps[a.off + 1].type == ActionType::Delay);
  CHECK_EQ(g_profile.steps[a.off + 1].amount, 100);
  const Action& t = g_profile.steps[a.off + 2];
  CHECK(t.type == ActionType::Text);
  CHECK_EQ(t.len, 7);  // "héllo\n": é is 2 bytes in UTF-8
}

static void other_types() {
  const std::string k = R"({"label":"A","tap":{"type":"media","code":"MUTE"},
      "hold":{"type":"mouse","scroll":-3},"fn":{"type":"profile","target":"media"}})";
  CHECK(parse_str(profile_with(k).c_str()));
  CHECK_EQ(g_profile.keys[0].tap.code, 0xE2);
  CHECK_EQ(g_profile.keys[0].hold.amount, -3);
  CHECK(g_profile.keys[0].fn.sub == static_cast<uint8_t>(ProfileTarget::ById));
  CHECK_EQ(g_profile.keys[0].fn.len, 5);
}

static void error_paths() {
  ParseError e;
  CHECK(!parse_str(profile_with(R"({"label":"A","tap":{"type":"keys","keys":"NOPE"}})").c_str(), &e));
  CHECK(std::strcmp(e.path, "keys[0].tap.keys") == 0);

  CHECK(!parse_str(R"({"id":"t","name":"T","keys":[]})", &e));
  CHECK(std::strcmp(e.path, "keys") == 0);

  CHECK(!parse_str(R"({"id":"BAD ID","name":"T","keys":[]})", &e));
  CHECK(std::strcmp(e.path, "id") == 0);

  CHECK(!parse_str(R"({"name":"T","keys":[]})", &e));
  CHECK(std::strcmp(e.path, "id") == 0);

  CHECK(!parse_str("not json", &e));

  CHECK(!parse_str(profile_with(R"({"label":"ThisIsTooLongForALabel"})").c_str(), &e));
  CHECK(std::strcmp(e.path, "keys[0].label") == 0);

  CHECK(!parse_str(profile_with(R"({"label":"A","tap":{"type":"delay","ms":5}})").c_str(), &e));
  CHECK(!parse_str(profile_with(R"({"label":"A","tap":{"type":"seq","steps":[{"type":"seq","steps":[{"type":"none"}]}]}})").c_str(), &e));
  CHECK(!parse_str(profile_with(R"({"label":"A","tap":{"type":"mouse"}})").c_str(), &e));
  CHECK(!parse_str(profile_with(R"({"label":"A","tap":{"type":"media","code":"NOPE"}})").c_str(), &e));
  CHECK(!parse_str(R"({"id":"t","name":"T","icon":"nope","keys":[]})", &e));
  CHECK(std::strcmp(e.path, "icon") == 0);
  CHECK(!parse_str(R"({"id":"t","name":"T","color":"red","keys":[]})", &e));
}

static void pool_overflow_is_reported() {
  // 5 texts of 120 chars = 600 bytes > 512-byte pool.
  std::string txt(120, 'a');
  std::string k = "[";
  for (int i = 0; i < 9; ++i) {
    if (i) k += ",";
    k += R"({"label":"x","tap":{"type":"text","text":")" + txt + R"("}})";
  }
  k += "]";
  ParseError e;
  CHECK(!parse_str((R"({"id":"t","name":"T","keys":)" + k + "}").c_str(), &e));
  CHECK(std::strstr(e.msg, "pool") != nullptr);
}

static void shipped_profiles_are_valid() {
  const std::string dir = std::string(REPO_DIR) + "/profiles";
  DIR* d = opendir(dir.c_str());
  CHECK(d != nullptr);
  if (!d) return;
  int count = 0;
  while (dirent* ent = readdir(d)) {
    const std::string name = ent->d_name;
    if (name.size() < 6 || name.substr(name.size() - 5) != ".json") continue;
    std::string text;
    FILE* f = std::fopen((dir + "/" + name).c_str(), "rb");
    CHECK(f != nullptr);
    if (!f) continue;
    char buf[512];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, n);
    std::fclose(f);
    ParseError e;
    const bool ok = parse_profile(text.data(), text.size(), &g_profile, &e);
    if (!ok) std::printf("profile %s: %s: %s\n", name.c_str(), e.path, e.msg);
    CHECK(ok);
    ++count;
  }
  closedir(d);
  CHECK(count >= 5);
}

int main() {
  minimal_profile_is_valid();
  keys_action_is_parsed();
  text_and_seq();
  other_types();
  error_paths();
  pool_overflow_is_reported();
  shipped_profiles_are_valid();
  return test_failures();
}
