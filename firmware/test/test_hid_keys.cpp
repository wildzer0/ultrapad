// Unit tests for hid_keys (key names, combos, PRIMARY resolution).
#include <cstring>

#include "actions/hid_keys.h"
#include "test_util.h"

using namespace hidkeys;

static bool parse(const char* text, KeyCombo* combo) {
    return parse_combo(text, std::strlen(text), combo);
}

static void single_keys() {
    KeyCombo combo;
    CHECK(parse("F5", &combo));
    CHECK_EQ(combo.mods, 0);
    CHECK_EQ(combo.nkeys, 1);
    CHECK_EQ(combo.keys[0], 0x3E);
    CHECK(parse("a", &combo));  // case-insensitive
    CHECK_EQ(combo.keys[0], 0x04);
    CHECK(parse("0", &combo));
    CHECK_EQ(combo.keys[0], 0x27);
    CHECK(parse("F13", &combo));
    CHECK_EQ(combo.keys[0], 0x68);
    CHECK(parse("F24", &combo));
    CHECK_EQ(combo.keys[0], 0x73);
}

static void combos() {
    KeyCombo combo;
    CHECK(parse("PRIMARY+SHIFT+P", &combo));
    CHECK_EQ(combo.mods, kModPrimary | kModShift);
    CHECK_EQ(combo.keys[0], 0x13);
    CHECK(parse("CTRL+GRAVE", &combo));
    CHECK_EQ(combo.mods, kModCtrl);
    CHECK_EQ(combo.keys[0], 0x35);
    CHECK(parse("SHIFT+F11", &combo));
    CHECK_EQ(combo.mods, kModShift);
    CHECK_EQ(combo.keys[0], 0x44);
}

static void invalid_input() {
    KeyCombo combo;
    CHECK(!parse("", &combo));
    CHECK(!parse("CTRL", &combo));   // modifier only
    CHECK(!parse("CTRL+", &combo));  // empty token
    CHECK(!parse("+A", &combo));
    CHECK(!parse("A++B", &combo));
    CHECK(!parse("NOPE", &combo));
    CHECK(!parse("F25", &combo));
    CHECK(!parse("A+B+C+D+E", &combo));  // too many keys
}

static void primary_resolution() {
    CHECK_EQ(resolve_mods(kModPrimary | kModShift, HostOs::Win), kModCtrl | kModShift);
    CHECK_EQ(resolve_mods(kModPrimary | kModShift, HostOs::Linux), kModCtrl | kModShift);
    CHECK_EQ(resolve_mods(kModPrimary | kModShift, HostOs::Mac), kModGui | kModShift);
    CHECK_EQ(resolve_mods(kModAlt, HostOs::Mac), kModAlt);
}

static void media_codes() {
    uint16_t usage = 0;
    CHECK(lookup_media("VOL_UP", 6, &usage));
    CHECK_EQ(usage, 0xE9);
    CHECK(!lookup_media("NOPE", 4, &usage));
}

int main() {
    single_keys();
    combos();
    invalid_input();
    primary_resolution();
    media_codes();
    return test_failures();
}
