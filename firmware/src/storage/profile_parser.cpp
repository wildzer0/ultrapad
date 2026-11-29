/**
 * @file profile_parser.cpp
 * @brief See profile_parser.h.
 */
#include "storage/profile_parser.h"

#include <cstdio>
#include <cstring>

#include "storage/json_view.h"

namespace {

// 4 KB of JSON never needs more than ~900 tokens in practice; 1024 leaves headroom.
constexpr int kMaxTokens = 1024;
// Static token array: parsing never allocates. Core 0 only (shared with nothing else, not reentrant).
jsmntok_t g_tokens[kMaxTokens];

// Parsing context passed down the recursive-descent functions: the JSON view, the profile being filled and where to report the first error.
struct Ctx {
  JsonView* v;
  Profile* p;
  ParseError* err;
};

// Record the FIRST problem (JSON path + message, e.g. "keys[3].tap.keys: invalid key combination")
// and return false so callers can `return fail(...)`. The web app shows the path next to the field.
bool fail(Ctx& c, const char* path, const char* msg) {
  if (c.err) {
    std::snprintf(c.err->path, sizeof(c.err->path), "%s", path);
    std::snprintf(c.err->msg, sizeof(c.err->msg), "%s", msg);
  }
  return false;
}

/** Copy a required string field of `obj` into dst. */
bool get_str(Ctx& c, int obj, const char* key, const char* path, char* dst, size_t cap,
             bool required) {
  const int t = c.v->find(obj, key);
  char sub[96];
  std::snprintf(sub, sizeof(sub), "%s%s%s", path, path[0] ? "." : "", key);
  if (t < 0) {
    if (required) return fail(c, sub, "missing field");
    dst[0] = '\0';
    return true;
  }
  if (!c.v->is_string(t)) return fail(c, sub, "must be a string");
  if (c.v->copy_string(t, dst, cap) < 0) return fail(c, sub, "too long");
  return true;
}

/** Append a string to the pool. @return false if full. */
// Strings (texts, profile ids) live in one fixed pool inside the Profile; an action stores only offset+length.
bool pool_add(Profile* p, const char* s, size_t n, uint16_t* off) {
  if (p->pool_used + n > limits::kPoolSize) return false;
  std::memcpy(p->pool + p->pool_used, s, n);
  *off = p->pool_used;
  p->pool_used = static_cast<uint16_t>(p->pool_used + n);
  return true;
}

// Forward declaration: seq steps are themselves actions.
bool parse_action(Ctx& c, int t, const char* path, Action* out, bool in_seq);

// A sequence is stored as a slice of the profile-wide steps[] array (off = first step, len = count).
// Slots are reserved BEFORE parsing the steps; the limits are 12 steps per seq and kMaxSteps per profile.
bool parse_seq(Ctx& c, int obj, const char* path, Action* out) {
  const int st = c.v->find(obj, "steps");
  char sub[96];
  std::snprintf(sub, sizeof(sub), "%s.steps", path);
  if (st < 0 || !c.v->is_array(st)) return fail(c, sub, "steps must be an array");
  const int n = c.v->at(st).size;
  if (n < 1 || n > static_cast<int>(limits::kMaxSeqLen)) return fail(c, sub, "1..12 steps");
  if (c.p->nsteps + n > static_cast<int>(limits::kMaxSteps)) return fail(c, sub, "too many steps in profile");

  const uint8_t first = c.p->nsteps;
  c.p->nsteps = static_cast<uint8_t>(c.p->nsteps + n);  // reserve before filling
  int j = st + 1;
  for (int i = 0; i < n; ++i) {
    char ip[112];
    std::snprintf(ip, sizeof(ip), "%s[%d]", sub, i);
    if (!parse_action(c, j, ip, &c.p->steps[first + i], true)) return false;
    j = c.v->skip(j);
  }
  out->type = ActionType::Seq;
  out->off = first;
  out->len = static_cast<uint16_t>(n);
  return true;
}

// Exactly one of scroll / hscroll / click; scroll values are small signed numbers sent as HID wheel ticks.
bool parse_mouse(Ctx& c, int obj, const char* path, Action* out) {
  char sub[96];
  int32_t n = 0;
  int t = c.v->find(obj, "scroll");
  if (t >= 0) {
    std::snprintf(sub, sizeof(sub), "%s.scroll", path);
    if (!c.v->get_int(t, &n) || n < -127 || n > 127) return fail(c, sub, "integer -127..127");
    out->sub = static_cast<uint8_t>(MouseKind::Scroll);
    out->amount = static_cast<int16_t>(n);
    return true;
  }
  t = c.v->find(obj, "hscroll");
  if (t >= 0) {
    std::snprintf(sub, sizeof(sub), "%s.hscroll", path);
    if (!c.v->get_int(t, &n) || n < -127 || n > 127) return fail(c, sub, "integer -127..127");
    out->sub = static_cast<uint8_t>(MouseKind::HScroll);
    out->amount = static_cast<int16_t>(n);
    return true;
  }
  t = c.v->find(obj, "click");
  std::snprintf(sub, sizeof(sub), "%s.click", path);
  if (t < 0) return fail(c, path, "mouse needs scroll, hscroll or click");
  out->sub = static_cast<uint8_t>(MouseKind::Click);
  if (c.v->str_equals(t, "left")) out->code = kMouseLeft;
  else if (c.v->str_equals(t, "right")) out->code = kMouseRight;
  else if (c.v->str_equals(t, "middle")) out->code = kMouseMiddle;
  else return fail(c, sub, "left, right or middle");
  return true;
}

// Parse one action object. To ADD an action type: a new branch here, a new ActionType (action.h), a
// case in Executor::press (and step), describe.cpp, schema/profile.schema.json, the web app model,
// and the tests. `in_seq` restricts the types: no nested seq, and `delay` only inside a seq.
bool parse_action(Ctx& c, int t, const char* path, Action* out, bool in_seq) {
  *out = Action();
  if (!c.v->is_object(t)) return fail(c, path, "must be an object");
  char type[12];
  char sub[96];
  if (!get_str(c, t, "type", path, type, sizeof(type), true)) return false;
  std::snprintf(sub, sizeof(sub), "%s.type", path);

  if (!std::strcmp(type, "none")) { out->type = ActionType::None; return true; }

  if (!std::strcmp(type, "keys")) {
    char combo[64];
    if (!get_str(c, t, "keys", path, combo, sizeof(combo), true)) return false;
    hidkeys::KeyCombo kc;
    if (!hidkeys::parse_combo(combo, std::strlen(combo), &kc)) {
      std::snprintf(sub, sizeof(sub), "%s.keys", path);
      return fail(c, sub, "invalid key combination");
    }
    out->type = ActionType::Keys;
    out->mods = kc.mods;
    out->nkeys = kc.nkeys;
    std::memcpy(out->keys, kc.keys, sizeof(out->keys));
    return true;
  }

  if (!std::strcmp(type, "text")) {
    char text[limits::kMaxTextLen + 1];
    std::snprintf(sub, sizeof(sub), "%s.text", path);
    if (c.v->find(t, "text") < 0) return fail(c, sub, "missing field");
    if (!get_str(c, t, "text", path, text, sizeof(text), true)) return false;
    if (text[0] == '\0') return fail(c, sub, "empty text");
    uint16_t off = 0;
    const size_t n = std::strlen(text);
    if (!pool_add(c.p, text, n, &off)) return fail(c, sub, "profile text pool full");
    out->type = ActionType::Text;
    out->off = off;
    out->len = static_cast<uint16_t>(n);
    return true;
  }

  if (!std::strcmp(type, "seq")) {
    if (in_seq) return fail(c, sub, "seq cannot be nested");
    return parse_seq(c, t, path, out);
  }

  if (!std::strcmp(type, "delay")) {
    if (!in_seq) return fail(c, sub, "delay only allowed inside seq");
    int32_t ms = 0;
    const int m = c.v->find(t, "ms");
    std::snprintf(sub, sizeof(sub), "%s.ms", path);
    if (m < 0 || !c.v->get_int(m, &ms) || ms < 0 || ms > 5000) return fail(c, sub, "integer 0..5000");
    out->type = ActionType::Delay;
    out->amount = static_cast<int16_t>(ms);
    return true;
  }

  if (!std::strcmp(type, "media")) {
    char name[16];
    if (!get_str(c, t, "code", path, name, sizeof(name), true)) return false;
    uint16_t usage = 0;
    if (!hidkeys::lookup_media(name, std::strlen(name), &usage)) {
      std::snprintf(sub, sizeof(sub), "%s.code", path);
      return fail(c, sub, "unknown media code");
    }
    out->type = ActionType::Media;
    out->code = usage;
    return true;
  }

  if (!std::strcmp(type, "mouse")) {
    out->type = ActionType::Mouse;
    return parse_mouse(c, t, path, out);
  }

  if (!std::strcmp(type, "profile")) {
    char target[limits::kIdMax + 1];
    if (!get_str(c, t, "target", path, target, sizeof(target), true)) return false;
    out->type = ActionType::Profile;
    if (!std::strcmp(target, "next")) { out->sub = static_cast<uint8_t>(ProfileTarget::Next); return true; }
    if (!std::strcmp(target, "prev")) { out->sub = static_cast<uint8_t>(ProfileTarget::Prev); return true; }
    std::snprintf(sub, sizeof(sub), "%s.target", path);
    if (!is_valid_profile_id(target, std::strlen(target))) return fail(c, sub, "invalid profile id");
    uint16_t off = 0;
    if (!pool_add(c.p, target, std::strlen(target), &off)) return fail(c, sub, "profile text pool full");
    out->sub = static_cast<uint8_t>(ProfileTarget::ById);
    out->off = off;
    out->len = static_cast<uint16_t>(std::strlen(target));
    return true;
  }

  return fail(c, sub, "unknown action type");
}

/** Optional action field (tap/hold/fn/cw/...) of obj. */
// A missing tap/hold/fn/cw/ccw/click is simply 'no action' (ActionType::None).
bool parse_optional_action(Ctx& c, int obj, const char* key, const char* path, Action* out) {
  const int t = c.v->find(obj, key);
  if (t < 0) { *out = Action(); return true; }
  char sub[96];
  std::snprintf(sub, sizeof(sub), "%s.%s", path, key);
  return parse_action(c, t, sub, out, false);
}

// "#RRGGBB" -> 0xRRGGBB. Optional; the default colour is kept when absent.
bool parse_color(Ctx& c, int root, uint32_t* out) {
  const int t = c.v->find(root, "color");
  if (t < 0) return true;  // keep default
  char s[12];
  if (!c.v->is_string(t) || c.v->copy_string(t, s, sizeof(s)) != 7 || s[0] != '#')
    return fail(c, "color", "expected #RRGGBB");
  uint32_t v = 0;
  for (int i = 1; i < 7; ++i) {
    const char ch = s[i];
    int d;
    if (ch >= '0' && ch <= '9') d = ch - '0';
    else if (ch >= 'a' && ch <= 'f') d = ch - 'a' + 10;
    else if (ch >= 'A' && ch <= 'F') d = ch - 'A' + 10;
    else return fail(c, "color", "expected #RRGGBB");
    v = (v << 4) | static_cast<uint32_t>(d);
  }
  *out = v;
  return true;
}

}  // namespace

// Profile ids end up in file names (/profiles/<id>.json), hence the strict character set.
bool is_valid_profile_id(const char* id, size_t len) {
  if (len < 1 || len > limits::kIdMax) return false;
  for (size_t i = 0; i < len; ++i) {
    const char ch = id[i];
    const bool ok = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_';
    if (!ok) return false;
  }
  return true;
}

int icon_from_name(const char* name, size_t len) {
  for (uint8_t i = 0; i < kIconCount; ++i) {
    if (std::strlen(kIconNames[i]) == len && std::memcmp(kIconNames[i], name, len) == 0) return i;
  }
  return -1;
}

// Validate a whole profile and convert it into the fixed-size Profile struct (no heap). This is the
// single gatekeeper: the same rules as schema/profile.schema.json, which the web app uses. A change
// to one of them must change the other (and the profiles in profiles/ and the tests).
// Order: size check, JSON syntax, id/name/icon/colour, the 9 keys, the optional encoder.
bool parse_profile(const char* json, size_t len, Profile* out, ParseError* err) {
  Ctx c{nullptr, out, err};
  // Reject oversized input before touching the tokenizer.
  if (len > limits::kMaxProfileBytes) return fail(c, "", "profile larger than 4 KB");

  *out = Profile();
  jsmn_parser parser;
  jsmn_init(&parser);
  const int n = jsmn_parse(&parser, json, len, g_tokens, kMaxTokens);
  if (n < 1 || g_tokens[0].type != JSMN_OBJECT) {
    return fail(c, "", n == JSMN_ERROR_NOMEM ? "profile too complex" : "invalid JSON");
  }
  JsonView v(json, g_tokens, n);
  c.v = &v;

  char id[limits::kIdMax + 2];
  if (!get_str(c, 0, "id", "", id, sizeof(id), true)) return false;
  if (!is_valid_profile_id(id, std::strlen(id))) return fail(c, "id", "1..23 chars of a-z 0-9 - _");
  std::strcpy(out->id, id);

  if (!get_str(c, 0, "name", "", out->name, sizeof(out->name), true)) return false;
  if (out->name[0] == '\0') return fail(c, "name", "empty name");

  char icon[24];
  if (!get_str(c, 0, "icon", "", icon, sizeof(icon), false)) return false;
  if (icon[0] != '\0') {
    const int idx = icon_from_name(icon, std::strlen(icon));
    if (idx < 0) return fail(c, "icon", "unknown icon");
    out->icon = static_cast<uint8_t>(idx);
  }
  if (!parse_color(c, 0, &out->color)) return false;

  const int keys = v.find(0, "keys");
  if (keys < 0 || !v.is_array(keys) || v.at(keys).size != cfg::kKeyCount)
    return fail(c, "keys", "must be an array of 9 keys");
  int j = keys + 1;
  for (int i = 0; i < cfg::kKeyCount; ++i) {
    char path[32];
    std::snprintf(path, sizeof(path), "keys[%d]", i);
    if (!v.is_object(j)) return fail(c, path, "must be an object");
    KeyBinding& kb = out->keys[i];
    if (!get_str(c, j, "label", path, kb.label, sizeof(kb.label), true)) return false;
    if (!parse_optional_action(c, j, "tap", path, &kb.tap)) return false;
    if (!parse_optional_action(c, j, "hold", path, &kb.hold)) return false;
    if (!parse_optional_action(c, j, "fn", path, &kb.fn)) return false;
    j = v.skip(j);
  }

  const int enc = v.find(0, "encoder");
  if (enc >= 0) {
    if (!v.is_object(enc)) return fail(c, "encoder", "must be an object");
    if (!get_str(c, enc, "label", "encoder", out->encoder.label, sizeof(out->encoder.label), false))
      return false;
    if (!parse_optional_action(c, enc, "cw", "encoder", &out->encoder.cw)) return false;
    if (!parse_optional_action(c, enc, "ccw", "encoder", &out->encoder.ccw)) return false;
    if (!parse_optional_action(c, enc, "click", "encoder", &out->encoder.click)) return false;
  }
  return true;
}
