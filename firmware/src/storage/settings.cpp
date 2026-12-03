/**
 * @file settings.cpp
 * @brief See settings.h.
 */
#include "storage/settings.h"

#include <cstdio>
#include <cstring>

#include "storage/icon_store.h"
#include "storage/json_view.h"

namespace {

// Enum <-> text used in settings.json and in the protocol (get_settings / set_settings).
const char* os_name(hidkeys::HostOs host_os) {
    return host_os == hidkeys::HostOs::Mac ? "mac" : host_os == hidkeys::HostOs::Linux ? "linux" : "win";
}
const char* layout_name(Layout layout) {
    return layout == Layout::ItWin ? "it-win" : layout == Layout::ItMac ? "it-mac" : "us";
}
const char* home_name(uint8_t home_style) {
    return home_style == 1 ? "name" : home_style == 2 ? "icon-large" : home_style == 3 ? "map" : "icon";
}

const char* const kStandbyNames[] = {"logo", "icon", "text", "blank"};

// "#RRGGBB" -> 0xRRGGBB. @return false for anything else.
bool parse_hex(const char* text, uint32_t* out) {
    if (text[0] != '#' || std::strlen(text) != 7) return false;
    uint32_t value = 0;
    for (int index = 1; index < 7; ++index) {
        const char digit = text[index];
        int        nibble;
        if (digit >= '0' && digit <= '9')
            nibble = digit - '0';
        else if (digit >= 'a' && digit <= 'f')
            nibble = digit - 'a' + 10;
        else if (digit >= 'A' && digit <= 'F')
            nibble = digit - 'A' + 10;
        else
            return false;
        value = (value << 4) | static_cast<uint32_t>(nibble);
    }
    *out = value;
    return true;
}

// Plain printable ASCII, without the two characters JSON has to escape: the text is written back with snprintf.
bool plain_text(const char* text) {
    for (; *text; ++text)
        if (*text < 0x20 || *text > 0x7E || *text == '"' || *text == '\\') return false;
    return true;
}

// The standby icon as JSON text: "" (the profile's), a built-in name or "custom:<id>".
void standby_icon_text(const Settings& settings, char* out, size_t cap) {
    if (settings.standby_icon == kIconCustom)
        std::snprintf(out, cap, "custom:%s", settings.standby_icon_id);
    else if (settings.standby_icon < kIconCount)
        std::snprintf(out, cap, "%s", kIconNames[settings.standby_icon]);
    else
        out[0] = '\0';
}

// The timer presets as a JSON array of seconds, e.g. [240,90].
void presets_to_text(const Settings& settings, char* out, size_t cap) {
    size_t length = 0;
    out[length++] = '[';
    for (uint8_t index = 0; index < settings.ntimer_presets; ++index) {
        const int written = std::snprintf(out + length, cap - length, "%s%lu", index ? "," : "",
                                          static_cast<unsigned long>(settings.timer_presets[index]));
        if (written < 0 || length + static_cast<size_t>(written) + 2 > cap) break;
        length += static_cast<size_t>(written);
    }
    out[length++] = ']';
    out[length]   = '\0';
}

// A colour setting that may be "default": "" in JSON, 0 inside.
void colour_text(uint32_t rgb, char* out, size_t cap) {
    if (rgb == 0)
        out[0] = '\0';
    else
        std::snprintf(out, cap, "#%06X", static_cast<unsigned>(rgb & 0xFFFFFF));
}

// Static tokens: settings.json is small (a few hundred bytes).
jsmntok_t g_tok[128];

bool set_err(char* err, size_t cap, const char* msg) {
    if (err && cap) std::snprintf(err, cap, "%s", msg);
    return false;
}

}  // namespace

// Serialise to the same JSON the web app sees. Returns the length or -1 if `cap` is too small.
int settings_to_json(const Settings& settings, char* out, size_t cap) {
    char icon_text[kIconIdMax + 10], work_text[8], rest_text[8], done_text[8];
    standby_icon_text(settings, icon_text, sizeof(icon_text));
    colour_text(settings.timer_work, work_text, sizeof(work_text));
    colour_text(settings.timer_rest, rest_text, sizeof(rest_text));
    colour_text(settings.timer_done, done_text, sizeof(done_text));
    char presets_text[kTimerPresetsMax * 7 + 3];
    presets_to_text(settings, presets_text, sizeof(presets_text));
    int length =
        std::snprintf(out, cap,
                      "{\"os\":\"%s\",\"layout\":\"%s\",\"brightness\":%u,\"dim_s\":%u,"
                      "\"off_s\":%u,\"rotation\":%u,\"home\":\"%s\",\"long_press_ms\":%u,\"hold_ms\":%u,"
                      "\"enc_invert\":%s,\"home_timeout_s\":%u,\"release_trigger\":%s,\"combo_ms\":%u,\"tap_ms\":%u,"
                      "\"standby\":\"%s\",\"standby_text\":\"%s\",\"standby_icon\":\"%s\","
                      "\"standby_color\":\"#%06X\",\"standby_level\":%u,\"timer_work\":\"%s\","
                      "\"timer_rest\":\"%s\",\"timer_done\":\"%s\",\"timer_presets\":%s,"
                      "\"active\":\"%s\",\"order\":[",
                      os_name(settings.os), layout_name(settings.layout), settings.brightness, settings.dim_s,
                      settings.off_s, settings.rotation, home_name(settings.home_style), settings.long_press_ms,
                      settings.key_hold_ms, settings.encoder_invert ? "true" : "false", settings.home_timeout_s,
                      settings.release_trigger ? "true" : "false", settings.combo_ms, settings.tap_ms,
                      kStandbyNames[settings.standby_style < 4 ? settings.standby_style : 0], settings.standby_text,
                      icon_text, static_cast<unsigned>(settings.standby_color & 0xFFFFFF), settings.standby_level,
                      work_text, rest_text, done_text, presets_text, settings.active);
    if (length < 0 || static_cast<size_t>(length) >= cap) return -1;
    for (uint8_t order_index = 0; order_index < settings.norder; ++order_index) {
        const int written =
            std::snprintf(out + length, cap - length, "%s\"%s\"", order_index ? "," : "", settings.order[order_index]);
        if (written < 0 || static_cast<size_t>(length + written) >= cap) return -1;
        length += written;
    }
    if (static_cast<size_t>(length) + 3 > cap) return -1;
    out[length++] = ']';
    out[length++] = '}';
    out[length]   = '\0';
    return length;
}

// Merge a JSON object into `s`: only the fields that are present change, so the web app can send
// {"os":"mac"} alone. Works on a copy and commits at the end, so ANY error leaves `s` untouched.
// `include_order` is true only when loading from flash: the protocol must not change active/order
// through set_settings (it has activate / order for that).
bool settings_apply_json(Settings* settings, const char* json, size_t len, bool include_order, char* err,
                         size_t err_cap) {
    jsmn_parser parser;
    jsmn_init(&parser);
    const int token_count = jsmn_parse(&parser, json, len, g_tok, 128);
    if (token_count < 1 || g_tok[0].type != JSMN_OBJECT) return set_err(err, err_cap, "invalid JSON");
    JsonView view(json, g_tok, token_count);
    Settings updated = *settings;  // work on a copy so a failure leaves `s` untouched
    char     buf[40];
    int32_t  num = 0;
    int      token;

    if ((token = view.find(0, "os")) >= 0) {
        if (view.str_equals(token, "win"))
            updated.os = hidkeys::HostOs::Win;
        else if (view.str_equals(token, "mac"))
            updated.os = hidkeys::HostOs::Mac;
        else if (view.str_equals(token, "linux"))
            updated.os = hidkeys::HostOs::Linux;
        else
            return set_err(err, err_cap, "os: win, mac or linux");
    }
    if ((token = view.find(0, "layout")) >= 0) {
        if (view.str_equals(token, "us"))
            updated.layout = Layout::Us;
        else if (view.str_equals(token, "it-win"))
            updated.layout = Layout::ItWin;
        else if (view.str_equals(token, "it-mac"))
            updated.layout = Layout::ItMac;
        else
            return set_err(err, err_cap, "layout: us, it-win or it-mac");
    }
    if ((token = view.find(0, "brightness")) >= 0) {
        if (!view.get_int(token, &num) || num < 5 || num > 100) return set_err(err, err_cap, "brightness: 5..100");
        updated.brightness = static_cast<uint8_t>(num);
    }
    if ((token = view.find(0, "dim_s")) >= 0) {
        if (!view.get_int(token, &num) || num < 0 || num > 3600) return set_err(err, err_cap, "dim_s: 0..3600");
        updated.dim_s = static_cast<uint16_t>(num);
    }
    if ((token = view.find(0, "off_s")) >= 0) {
        if (!view.get_int(token, &num) || num < 0 || num > 7200) return set_err(err, err_cap, "off_s: 0..7200");
        updated.off_s = static_cast<uint16_t>(num);
    }
    if ((token = view.find(0, "rotation")) >= 0) {
        if (!view.get_int(token, &num) || (num != 0 && num != 180)) return set_err(err, err_cap, "rotation: 0 or 180");
        updated.rotation = static_cast<uint16_t>(num);
    }
    if ((token = view.find(0, "home")) >= 0) {
        if (view.str_equals(token, "icon"))
            updated.home_style = 0;
        else if (view.str_equals(token, "name"))
            updated.home_style = 1;
        else if (view.str_equals(token, "icon-large"))
            updated.home_style = 2;
        else if (view.str_equals(token, "map"))
            updated.home_style = 3;
        else
            return set_err(err, err_cap, "home: icon, name, icon-large or map");
    }
    if ((token = view.find(0, "long_press_ms")) >= 0) {
        if (!view.get_int(token, &num) || num < 300 || num > 2000)
            return set_err(err, err_cap, "long_press_ms: 300..2000");
        updated.long_press_ms = static_cast<uint16_t>(num);
    }
    if ((token = view.find(0, "hold_ms")) >= 0) {
        if (!view.get_int(token, &num) || num < 150 || num > 1500) return set_err(err, err_cap, "hold_ms: 150..1500");
        updated.key_hold_ms = static_cast<uint16_t>(num);
    }
    if ((token = view.find(0, "combo_ms")) >= 0) {
        if (!view.get_int(token, &num) || num < 20 || num > 200) return set_err(err, err_cap, "combo_ms: 20..200");
        updated.combo_ms = static_cast<uint16_t>(num);
    }
    if ((token = view.find(0, "tap_ms")) >= 0) {
        if (!view.get_int(token, &num) || num < 100 || num > 600) return set_err(err, err_cap, "tap_ms: 100..600");
        updated.tap_ms = static_cast<uint16_t>(num);
    }
    if ((token = view.find(0, "standby")) >= 0) {
        int style = -1;
        for (int index = 0; index < 4; ++index)
            if (view.str_equals(token, kStandbyNames[index])) style = index;
        if (style < 0) return set_err(err, err_cap, "standby: logo, icon, text or blank");
        updated.standby_style = static_cast<uint8_t>(style);
    }
    if ((token = view.find(0, "standby_text")) >= 0) {
        if (!view.is_string(token) || view.copy_string(token, buf, kStandbyTextMax + 1) < 0 || !plain_text(buf))
            return set_err(err, err_cap, "standby_text: up to 12 plain characters");
        std::strcpy(updated.standby_text, buf);
    }
    if ((token = view.find(0, "standby_icon")) >= 0) {
        if (!view.is_string(token) || view.copy_string(token, buf, sizeof(buf)) < 0)
            return set_err(err, err_cap, "standby_icon: a name, custom:<id> or empty");
        updated.standby_icon_id[0] = '\0';
        if (buf[0] == '\0') {
            updated.standby_icon = kIconNone;
        } else if (!std::strncmp(buf, "custom:", 7)) {
            if (!icons::is_valid_id(buf + 7, std::strlen(buf + 7)))
                return set_err(err, err_cap, "standby_icon: custom:<1..12 of a-z 0-9 - _>");
            updated.standby_icon = kIconCustom;
            std::strcpy(updated.standby_icon_id, buf + 7);
        } else {
            const int position = icon_from_name(buf, std::strlen(buf));
            if (position < 0) return set_err(err, err_cap, "standby_icon: unknown icon");
            updated.standby_icon = static_cast<uint8_t>(position);
        }
    }
    if ((token = view.find(0, "standby_color")) >= 0) {
        if (!view.is_string(token) || view.copy_string(token, buf, sizeof(buf)) < 0 ||
            !parse_hex(buf, &updated.standby_color))
            return set_err(err, err_cap, "standby_color: #RRGGBB");
    }
    if ((token = view.find(0, "standby_level")) >= 0) {
        if (!view.get_int(token, &num) || num < 5 || num > 60) return set_err(err, err_cap, "standby_level: 5..60");
        updated.standby_level = static_cast<uint8_t>(num);
    }
    struct TimerColour {
        const char* key;
        uint32_t*   field;
    };
    const TimerColour timer_colours[] = {
        {"timer_work", &updated.timer_work}, {"timer_rest", &updated.timer_rest}, {"timer_done", &updated.timer_done}};
    for (const TimerColour& colour : timer_colours) {
        if ((token = view.find(0, colour.key)) < 0) continue;
        if (!view.is_string(token) || view.copy_string(token, buf, sizeof(buf)) < 0)
            return set_err(err, err_cap, "timer colours: #RRGGBB or empty");
        if (buf[0] == '\0') {
            *colour.field = 0;  // back to the default
        } else if (!parse_hex(buf, colour.field) || *colour.field == 0) {
            return set_err(err, err_cap, "timer colours: #RRGGBB (not black) or empty");
        }
    }
    if ((token = view.find(0, "timer_presets")) >= 0) {
        if (!view.is_array(token) || view.at(token).size > static_cast<int>(kTimerPresetsMax))
            return set_err(err, err_cap, "timer_presets: up to 6 durations in seconds");
        uint8_t count  = 0;
        int     cursor = token + 1;
        for (int index = 0; index < view.at(token).size; ++index) {
            int32_t seconds = 0;
            if (!view.get_int(cursor, &seconds) || seconds < 5 || seconds > 43200)
                return set_err(err, err_cap, "timer_presets: each 5..43200 seconds");
            updated.timer_presets[count++] = static_cast<uint32_t>(seconds);
            cursor                         = view.skip(cursor);
        }
        updated.ntimer_presets = count;
    }
    if ((token = view.find(0, "enc_invert")) >= 0) {
        bool flag = false;
        if (!view.get_bool(token, &flag)) return set_err(err, err_cap, "enc_invert: true or false");
        updated.encoder_invert = flag;
    }
    if ((token = view.find(0, "home_timeout_s")) >= 0) {
        if (!view.get_int(token, &num) || num < 0 || num > 3600)
            return set_err(err, err_cap, "home_timeout_s: 0..3600");
        updated.home_timeout_s = static_cast<uint16_t>(num);
    }
    if ((token = view.find(0, "release_trigger")) >= 0) {
        bool flag = false;
        if (!view.get_bool(token, &flag)) return set_err(err, err_cap, "release_trigger: true or false");
        updated.release_trigger = flag;
    }
    if (include_order) {
        if ((token = view.find(0, "active")) >= 0 && view.copy_string(token, buf, sizeof(buf)) >= 0 &&
            std::strlen(buf) <= limits::kIdMax) {
            std::strcpy(updated.active, buf);
        }
        if ((token = view.find(0, "order")) >= 0 && view.is_array(token)) {
            updated.norder = 0;
            int cursor     = token + 1;
            for (int order_index = 0; order_index < view.at(token).size && updated.norder < limits::kMaxProfiles;
                 ++order_index) {
                if (view.copy_string(cursor, buf, sizeof(buf)) >= 0 && std::strlen(buf) <= limits::kIdMax) {
                    std::strcpy(updated.order[updated.norder++], buf);
                }
                cursor = view.skip(cursor);
            }
        }
    }
    *settings = updated;
    return true;
}

// Load settings.json; a missing or corrupt file just means the defaults.
void settings_load(Storage& storage, Settings* settings) {
    *settings = Settings();
    char      buf[1536];
    const int bytes_read = storage.read(kSettingsPath, buf, sizeof(buf));
    if (bytes_read > 0) {
        if (!settings_apply_json(settings, buf, static_cast<size_t>(bytes_read), true, nullptr, 0))
            *settings = Settings();
    }
    settings->dirty = false;
}

// Write settings.json (a flash write: callers avoid doing it while a macro is typing).
bool settings_save(Storage& storage, Settings* settings) {
    char      buf[1536];
    const int length = settings_to_json(*settings, buf, sizeof(buf));
    if (length < 0 || !storage.write(kSettingsPath, buf, static_cast<size_t>(length))) return false;
    settings->dirty = false;
    return true;
}
