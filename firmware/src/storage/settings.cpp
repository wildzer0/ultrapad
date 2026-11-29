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
const char* os_name(hidkeys::HostOs os) {
  return os == hidkeys::HostOs::Mac ? "mac" : os == hidkeys::HostOs::Linux ? "linux" : "win";
}
const char* layout_name(Layout l) {
  return l == Layout::ItWin ? "it-win" : l == Layout::ItMac ? "it-mac" : "us";
}
const char* home_name(uint8_t h) { return h == 1 ? "name" : h == 2 ? "icon-large" : "icon"; }

// Static tokens: settings.json is small (a few hundred bytes).
jsmntok_t g_tok[128];

bool set_err(char* err, size_t cap, const char* msg) {
  if (err && cap) std::snprintf(err, cap, "%s", msg);
  return false;
}

}  // namespace

// Serialise to the same JSON the web app sees. Returns the length or -1 if `cap` is too small.
int settings_to_json(const Settings& s, char* out, size_t cap) {
  int n = std::snprintf(out, cap,
                        "{\"os\":\"%s\",\"layout\":\"%s\",\"brightness\":%u,\"dim_s\":%u,"
                        "\"off_s\":%u,\"rotation\":%u,\"home\":\"%s\",\"active\":\"%s\",\"order\":[",
                        os_name(s.os), layout_name(s.layout), s.brightness, s.dim_s, s.off_s,
                        s.rotation, home_name(s.home_style), s.active);
  if (n < 0 || static_cast<size_t>(n) >= cap) return -1;
  for (uint8_t i = 0; i < s.norder; ++i) {
    const int m = std::snprintf(out + n, cap - n, "%s\"%s\"", i ? "," : "", s.order[i]);
    if (m < 0 || static_cast<size_t>(n + m) >= cap) return -1;
    n += m;
  }
  if (static_cast<size_t>(n) + 3 > cap) return -1;
  out[n++] = ']';
  out[n++] = '}';
  out[n] = '\0';
  return n;
}

// Merge a JSON object into `s`: only the fields that are present change, so the web app can send
// {"os":"mac"} alone. Works on a copy and commits at the end, so ANY error leaves `s` untouched.
// `include_order` is true only when loading from flash: the protocol must not change active/order
// through set_settings (it has activate / order for that).
bool settings_apply_json(Settings* s, const char* json, size_t len, bool include_order,
                         char* err, size_t err_cap) {
  jsmn_parser p;
  jsmn_init(&p);
  const int n = jsmn_parse(&p, json, len, g_tok, 128);
  if (n < 1 || g_tok[0].type != JSMN_OBJECT) return set_err(err, err_cap, "invalid JSON");
  JsonView v(json, g_tok, n);
  Settings t = *s;  // work on a copy so a failure leaves `s` untouched
  char buf[32];
  int32_t num = 0;
  int k;

  if ((k = v.find(0, "os")) >= 0) {
    if (v.str_equals(k, "win")) t.os = hidkeys::HostOs::Win;
    else if (v.str_equals(k, "mac")) t.os = hidkeys::HostOs::Mac;
    else if (v.str_equals(k, "linux")) t.os = hidkeys::HostOs::Linux;
    else return set_err(err, err_cap, "os: win, mac or linux");
  }
  if ((k = v.find(0, "layout")) >= 0) {
    if (v.str_equals(k, "us")) t.layout = Layout::Us;
    else if (v.str_equals(k, "it-win")) t.layout = Layout::ItWin;
    else if (v.str_equals(k, "it-mac")) t.layout = Layout::ItMac;
    else return set_err(err, err_cap, "layout: us, it-win or it-mac");
  }
  if ((k = v.find(0, "brightness")) >= 0) {
    if (!v.get_int(k, &num) || num < 5 || num > 100) return set_err(err, err_cap, "brightness: 5..100");
    t.brightness = static_cast<uint8_t>(num);
  }
  if ((k = v.find(0, "dim_s")) >= 0) {
    if (!v.get_int(k, &num) || num < 0 || num > 3600) return set_err(err, err_cap, "dim_s: 0..3600");
    t.dim_s = static_cast<uint16_t>(num);
  }
  if ((k = v.find(0, "off_s")) >= 0) {
    if (!v.get_int(k, &num) || num < 0 || num > 7200) return set_err(err, err_cap, "off_s: 0..7200");
    t.off_s = static_cast<uint16_t>(num);
  }
  if ((k = v.find(0, "rotation")) >= 0) {
    if (!v.get_int(k, &num) || (num != 0 && num != 180)) return set_err(err, err_cap, "rotation: 0 or 180");
    t.rotation = static_cast<uint16_t>(num);
  }
  if ((k = v.find(0, "home")) >= 0) {
    if (v.str_equals(k, "icon")) t.home_style = 0;
    else if (v.str_equals(k, "name")) t.home_style = 1;
    else if (v.str_equals(k, "icon-large")) t.home_style = 2;
    else return set_err(err, err_cap, "home: icon, name or icon-large");
  }
  if (include_order) {
    if ((k = v.find(0, "active")) >= 0 && v.copy_string(k, buf, sizeof(buf)) >= 0 &&
        std::strlen(buf) <= limits::kIdMax) {
      std::strcpy(t.active, buf);
    }
    if ((k = v.find(0, "order")) >= 0 && v.is_array(k)) {
      t.norder = 0;
      int j = k + 1;
      for (int i = 0; i < v.at(k).size && t.norder < limits::kMaxProfiles; ++i) {
        if (v.copy_string(j, buf, sizeof(buf)) >= 0 && std::strlen(buf) <= limits::kIdMax) {
          std::strcpy(t.order[t.norder++], buf);
        }
        j = v.skip(j);
      }
    }
  }
  *s = t;
  return true;
}

// Load settings.json; a missing or corrupt file just means the defaults.
void settings_load(Storage& fs, Settings* s) {
  *s = Settings();
  char buf[1024];
  const int n = fs.read(kSettingsPath, buf, sizeof(buf));
  if (n > 0) {
    if (!settings_apply_json(s, buf, static_cast<size_t>(n), true, nullptr, 0)) *s = Settings();
  }
  s->dirty = false;
}

// Write settings.json (a flash write: callers avoid doing it while a macro is typing).
bool settings_save(Storage& fs, Settings* s) {
  char buf[1024];
  const int n = settings_to_json(*s, buf, sizeof(buf));
  if (n < 0 || !fs.write(kSettingsPath, buf, static_cast<size_t>(n))) return false;
  s->dirty = false;
  return true;
}
