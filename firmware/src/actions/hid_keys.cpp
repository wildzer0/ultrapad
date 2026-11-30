/**
 * @file hid_keys.cpp
 * @brief See hid_keys.h. Usage codes come from the USB HID Usage Tables (keyboard page 0x07,
 *        consumer page 0x0C).
 */
#include "actions/hid_keys.h"

#include <cstdio>
#include <cstring>

namespace hidkeys {

namespace {

struct Named {
    const char* name;
    uint8_t     usage;
};

// Keys that are not letters, digits or F1..F24 (those are computed).
// Names accepted in a "keys" combo, with their USB HID keyboard usage (page 0x07). The FIRST entry of
// a usage is its canonical name (key_name() prints it back); later ones are aliases. To support a
// new key add it here and to webapp/src/model/keys.ts (NAMED_KEYS and codeToKeyName).
const Named kNamedKeys[] = {
    {"ENTER", 0x28},      {"RETURN", 0x28},    {"ESC", 0x29},       {"ESCAPE", 0x29},         {"BACKSPACE", 0x2A},
    {"TAB", 0x2B},        {"SPACE", 0x2C},     {"MINUS", 0x2D},     {"EQUAL", 0x2E},          {"LBRACKET", 0x2F},
    {"RBRACKET", 0x30},   {"BACKSLASH", 0x31}, {"SEMICOLON", 0x33}, {"QUOTE", 0x34},          {"GRAVE", 0x35},
    {"COMMA", 0x36},      {"PERIOD", 0x37},    {"SLASH", 0x38},     {"CAPSLOCK", 0x39},       {"PRINTSCREEN", 0x46},
    {"SCROLLLOCK", 0x47}, {"PAUSE", 0x48},     {"INSERT", 0x49},    {"HOME", 0x4A},           {"PAGEUP", 0x4B},
    {"DELETE", 0x4C},     {"END", 0x4D},       {"PAGEDOWN", 0x4E},  {"RIGHT", 0x4F},          {"LEFT", 0x50},
    {"DOWN", 0x51},       {"UP", 0x52},        {"MENU", 0x65},      {"NONUSBACKSLASH", 0x64},
};

// Modifier names. PRIMARY is a placeholder resolved at press time by resolve_mods().
const Named kModifierNames[] = {
    {"CTRL", kModCtrl}, {"CONTROL", kModCtrl}, {"SHIFT", kModShift}, {"ALT", kModAlt},  {"OPTION", kModAlt},
    {"GUI", kModGui},   {"CMD", kModGui},      {"WIN", kModGui},     {"META", kModGui}, {"PRIMARY", kModPrimary},
};

struct Media {
    const char* name;
    uint16_t    usage;
};

// Consumer-control usages (page 0x0C): media keys, volume, screen brightness of the host.
const Media kMediaCodes[] = {
    {"VOL_UP", 0xE9}, {"VOL_DOWN", 0xEA}, {"MUTE", 0xE2},      {"PLAY_PAUSE", 0xCD},
    {"NEXT", 0xB5},   {"PREV", 0xB6},     {"BRIGHT_UP", 0x6F}, {"BRIGHT_DOWN", 0x70},
};

// ASCII-only upper-casing: names are case-insensitive, and no <cctype>/locale dependency.
char upper(char character) {
    return (character >= 'a' && character <= 'z') ? static_cast<char>(character - 'a' + 'A') : character;
}

// Compare a (not NUL-terminated) token with an UPPER-CASE name.
bool equals_ci(const char* token, size_t token_length, const char* name) {
    if (std::strlen(name) != token_length) return false;
    for (size_t char_index = 0; char_index < token_length; ++char_index) {
        if (upper(token[char_index]) != name[char_index]) return false;
    }
    return true;
}

}  // namespace

// Letters and digits map arithmetically (A=0x04.., 1=0x1E.., 0=0x27, note the 0 is after 9);
// F1-F12 are 0x3A-0x45 and F13-F24 are 0x68-0x73; everything else is in kNamedKeys.
bool lookup_key(const char* name, size_t len, uint8_t* usage) {
    if (len == 0) return false;
    const char first_letter = upper(name[0]);
    if (len == 1) {
        if (first_letter >= 'A' && first_letter <= 'Z') {
            *usage = static_cast<uint8_t>(0x04 + (first_letter - 'A'));
            return true;
        }
        if (first_letter >= '1' && first_letter <= '9') {
            *usage = static_cast<uint8_t>(0x1E + (first_letter - '1'));
            return true;
        }
        if (first_letter == '0') {
            *usage = 0x27;
            return true;
        }
    }
    if (first_letter == 'F' && len >= 2 && len <= 3) {
        int number = 0;
        for (size_t digit_index = 1; digit_index < len; ++digit_index) {
            if (name[digit_index] < '0' || name[digit_index] > '9') {
                number = -1;
                break;
            }
            number = number * 10 + (name[digit_index] - '0');
        }
        if (number >= 1 && number <= 12) {
            *usage = static_cast<uint8_t>(0x3A + (number - 1));
            return true;
        }
        if (number >= 13 && number <= 24) {
            *usage = static_cast<uint8_t>(0x68 + (number - 13));
            return true;
        }
    }
    for (const Named& named_key : kNamedKeys) {
        if (equals_ci(name, len, named_key.name)) {
            *usage = named_key.usage;
            return true;
        }
    }
    return false;
}

bool lookup_modifier(const char* name, size_t len, uint8_t* mod) {
    for (const Named& modifier : kModifierNames) {
        if (equals_ci(name, len, modifier.name)) {
            *mod = modifier.usage;
            return true;
        }
    }
    return false;
}

bool lookup_media(const char* name, size_t len, uint16_t* usage) {
    for (const Media& media : kMediaCodes) {
        if (equals_ci(name, len, media.name)) {
            *usage = media.usage;
            return true;
        }
    }
    return false;
}

// Split "PRIMARY+SHIFT+P" on '+': modifiers are OR-ed, other tokens become keys (up to
// kMaxComboKeys). Any unknown or empty token rejects the whole combo, and modifiers alone are not
// an action. The special token PLUS is the '+' character (EQUAL key; needs Shift on a US layout).
bool parse_combo(const char* text, size_t len, KeyCombo* out) {
    KeyCombo combo;
    size_t   start = 0;
    while (start <= len) {
        size_t end = start;
        while (end < len && text[end] != '+')
            ++end;
        const size_t token_length = end - start;
        if (token_length == 0) return false;  // empty token: "A++B", "+A", "A+"

        uint8_t mod   = 0;
        uint8_t usage = 0;
        if (equals_ci(text + start, token_length, "PLUS")) {
            usage = 0x2E;  // '+' lives on the EQUAL key (shifted) on a US layout
            if (combo.nkeys >= kMaxComboKeys) return false;
            combo.keys[combo.nkeys++] = usage;
        } else if (lookup_modifier(text + start, token_length, &mod)) {
            combo.mods = static_cast<uint8_t>(combo.mods | mod);
        } else if (lookup_key(text + start, token_length, &usage)) {
            if (combo.nkeys >= kMaxComboKeys) return false;
            combo.keys[combo.nkeys++] = usage;
        } else {
            return false;
        }
        if (end >= len) break;
        start = end + 1;
    }
    if (combo.nkeys == 0) return false;  // modifiers alone are not an action
    *out = combo;
    return true;
}

// Reverse of lookup_key(): used by describe_action() for the test screen and logs.
void key_name(uint8_t usage, char* buf, size_t cap) {
    if (cap == 0) return;
    const char* out = nullptr;
    char        name_buffer[8];
    if (usage >= 0x04 && usage <= 0x1D) {
        name_buffer[0] = static_cast<char>('A' + (usage - 0x04));
        name_buffer[1] = 0;
        out            = name_buffer;
    } else if (usage >= 0x1E && usage <= 0x26) {
        name_buffer[0] = static_cast<char>('1' + (usage - 0x1E));
        name_buffer[1] = 0;
        out            = name_buffer;
    } else if (usage == 0x27) {
        name_buffer[0] = '0';
        name_buffer[1] = 0;
        out            = name_buffer;
    } else if (usage >= 0x3A && usage <= 0x45) {
        std::snprintf(name_buffer, sizeof(name_buffer), "F%d", usage - 0x3A + 1);
        out = name_buffer;
    } else if (usage >= 0x68 && usage <= 0x73) {
        std::snprintf(name_buffer, sizeof(name_buffer), "F%d", usage - 0x68 + 13);
        out = name_buffer;
    } else {
        for (const Named& named_key : kNamedKeys) {
            if (named_key.usage == usage) {
                out = named_key.name;
                break;
            }  // first entry wins (canonical name)
        }
    }
    std::snprintf(buf, cap, "%s", out ? out : "?");
}

const char* media_name(uint16_t usage) {
    for (const Media& media : kMediaCodes) {
        if (media.usage == usage) return media.name;
    }
    return "?";
}

// PRIMARY -> GUI (macOS) or Ctrl (Windows, Linux): this is what makes one profile work on every OS.
uint8_t resolve_mods(uint8_t mods, HostOs host_os) {
    if (!(mods & kModPrimary)) return mods;
    const uint8_t base = static_cast<uint8_t>(mods & ~kModPrimary);
    return static_cast<uint8_t>(base | (host_os == HostOs::Mac ? kModGui : kModCtrl));
}

}  // namespace hidkeys
