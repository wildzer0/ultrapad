/**
 * @file settings.cpp
 * @brief See settings.h.
 */
#include "storage/settings.h"

#include <cstdio>
#include <cstring>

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
    return home_style == 1 ? "name" : home_style == 2 ? "icon-large" : "icon";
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
    int length =
        std::snprintf(out, cap,
                      "{\"os\":\"%s\",\"layout\":\"%s\",\"brightness\":%u,\"dim_s\":%u,"
                      "\"off_s\":%u,\"rotation\":%u,\"home\":\"%s\",\"long_press_ms\":%u,\"hold_ms\":%u,"
                      "\"enc_invert\":%s,\"home_timeout_s\":%u,\"release_trigger\":%s,\"combo_ms\":%u,\"tap_ms\":%u,"
                      "\"active\":\"%s\",\"order\":[",
                      os_name(settings.os), layout_name(settings.layout), settings.brightness, settings.dim_s,
                      settings.off_s, settings.rotation, home_name(settings.home_style), settings.long_press_ms,
                      settings.key_hold_ms, settings.encoder_invert ? "true" : "false", settings.home_timeout_s,
                      settings.release_trigger ? "true" : "false", settings.combo_ms, settings.tap_ms, settings.active);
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
    char     buf[32];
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
        else
            return set_err(err, err_cap, "home: icon, name or icon-large");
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
    char      buf[1024];
    const int bytes_read = storage.read(kSettingsPath, buf, sizeof(buf));
    if (bytes_read > 0) {
        if (!settings_apply_json(settings, buf, static_cast<size_t>(bytes_read), true, nullptr, 0))
            *settings = Settings();
    }
    settings->dirty = false;
}

// Write settings.json (a flash write: callers avoid doing it while a macro is typing).
bool settings_save(Storage& storage, Settings* settings) {
    char      buf[1024];
    const int length = settings_to_json(*settings, buf, sizeof(buf));
    if (length < 0 || !storage.write(kSettingsPath, buf, static_cast<size_t>(length))) return false;
    settings->dirty = false;
    return true;
}
