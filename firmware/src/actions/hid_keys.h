/**
 * @file hid_keys.h
 * @brief HID usage tables and parser for key combinations like "PRIMARY+SHIFT+P".
 *
 * Pure logic (no SDK): unit-tested on the PC.
 *
 * WHERE TO TOUCH:
 *  - Add a key name       -> kNamedKeys[] in hid_keys.cpp
 *  - Add a media code     -> kMediaCodes[] in hid_keys.cpp (and schema/profile.schema.json)
 *  - Add a modifier alias -> kModifierNames[] in hid_keys.cpp
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace hidkeys {

// Bit layout of the HID keyboard modifier byte (left-hand modifiers).
constexpr uint8_t kModCtrl  = 0x01;
constexpr uint8_t kModShift = 0x02;
constexpr uint8_t kModAlt   = 0x04;
constexpr uint8_t kModGui   = 0x08;
/** Placeholder bit (HID "right GUI", never used by us): means CTRL or GUI depending on the OS. */
constexpr uint8_t kModPrimary = 0x80;

/** Maximum number of non-modifier keys in one combination. */
constexpr uint8_t kMaxComboKeys = 4;

/** Host operating system, selects what PRIMARY means. */
enum class HostOs : uint8_t { Win = 0, Mac = 1, Linux = 2 };

/** A parsed combination: modifiers plus up to kMaxComboKeys HID usages. */
struct KeyCombo {
    uint8_t mods                = 0;
    uint8_t nkeys               = 0;
    uint8_t keys[kMaxComboKeys] = {};
};

/** Look up a key name ("A", "F5", "ENTER"...). Case-insensitive. @return false if unknown. */
bool lookup_key(const char* name, size_t len, uint8_t* usage);

/** Look up a modifier name ("CTRL", "SHIFT", "ALT", "GUI", "PRIMARY"). @return false if unknown. */
bool lookup_modifier(const char* name, size_t len, uint8_t* mod);

/** Look up a consumer-control name ("VOL_UP"...). @return false if unknown. */
bool lookup_media(const char* name, size_t len, uint16_t* usage);

/**
 * Parse a combination string such as "PRIMARY+SHIFT+F5". Tokens are separated by '+'.
 * A literal plus key is written "PLUS". @return false on unknown token, empty
 * token, no key at all or too many keys.
 */
bool parse_combo(const char* text, size_t len, KeyCombo* out);

/**
 * Reverse lookup: name of a usage for display (e.g. 0x3E -> "F5").
 * @param buf  receives a NUL-terminated name ("?" if unknown)
 */
void key_name(uint8_t usage, char* buf, size_t cap);

/** Reverse lookup of a consumer usage ("VOL_UP"...), "?" if unknown. */
const char* media_name(uint16_t usage);

/** Replace the PRIMARY placeholder with CTRL (win/linux) or GUI (mac). */
uint8_t resolve_mods(uint8_t mods, HostOs host_os);

}  // namespace hidkeys
