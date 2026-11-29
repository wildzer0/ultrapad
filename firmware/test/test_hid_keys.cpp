// Unit tests for hid_keys (key names, combos, PRIMARY resolution).
#include <cstring>

#include "actions/hid_keys.h"
#include "test_util.h"

using namespace hidkeys;

static bool parse(const char* s, KeyCombo* c) { return parse_combo(s, std::strlen(s), c); }

static void single_keys() {
  KeyCombo c;
  CHECK(parse("F5", &c));
  CHECK_EQ(c.mods, 0);
  CHECK_EQ(c.nkeys, 1);
  CHECK_EQ(c.keys[0], 0x3E);
  CHECK(parse("a", &c));  // case-insensitive
  CHECK_EQ(c.keys[0], 0x04);
  CHECK(parse("0", &c));
  CHECK_EQ(c.keys[0], 0x27);
  CHECK(parse("F13", &c));
  CHECK_EQ(c.keys[0], 0x68);
  CHECK(parse("F24", &c));
  CHECK_EQ(c.keys[0], 0x73);
}

static void combos() {
  KeyCombo c;
  CHECK(parse("PRIMARY+SHIFT+P", &c));
  CHECK_EQ(c.mods, kModPrimary | kModShift);
  CHECK_EQ(c.keys[0], 0x13);
  CHECK(parse("CTRL+GRAVE", &c));
  CHECK_EQ(c.mods, kModCtrl);
  CHECK_EQ(c.keys[0], 0x35);
  CHECK(parse("SHIFT+F11", &c));
  CHECK_EQ(c.mods, kModShift);
  CHECK_EQ(c.keys[0], 0x44);
}

static void invalid_input() {
  KeyCombo c;
  CHECK(!parse("", &c));
  CHECK(!parse("CTRL", &c));      // modifier only
  CHECK(!parse("CTRL+", &c));     // empty token
  CHECK(!parse("+A", &c));
  CHECK(!parse("A++B", &c));
  CHECK(!parse("NOPE", &c));
  CHECK(!parse("F25", &c));
  CHECK(!parse("A+B+C+D+E", &c)); // too many keys
}

static void primary_resolution() {
  CHECK_EQ(resolve_mods(kModPrimary | kModShift, HostOs::Win), kModCtrl | kModShift);
  CHECK_EQ(resolve_mods(kModPrimary | kModShift, HostOs::Linux), kModCtrl | kModShift);
  CHECK_EQ(resolve_mods(kModPrimary | kModShift, HostOs::Mac), kModGui | kModShift);
  CHECK_EQ(resolve_mods(kModAlt, HostOs::Mac), kModAlt);
}

static void media_codes() {
  uint16_t u = 0;
  CHECK(lookup_media("VOL_UP", 6, &u));
  CHECK_EQ(u, 0xE9);
  CHECK(!lookup_media("NOPE", 4, &u));
}

int main() {
  single_keys();
  combos();
  invalid_input();
  primary_resolution();
  media_codes();
  return test_failures();
}
