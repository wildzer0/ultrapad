/**
 * @file protocol.cpp
 * @brief See protocol.h.
 */
#include "protocol/protocol.h"

#include <cstdio>
#include <cstring>

#include "protocol/json_writer.h"
#include "storage/json_view.h"
#include "version.h"

namespace {

constexpr int kMaxTokens = 1100;  // a 4 KB profile inside a request needs ~900
jsmntok_t g_tok[kMaxTokens];
char g_file[limits::kMaxProfileBytes + 1];

void error(JsonWriter& w, long id, bool has_id, const char* code, const char* msg,
           const char* path = nullptr) {
  w.raw("{");
  if (has_id) { w.raw("\"id\":"); w.num(id); w.raw(","); }
  w.raw("\"ok\":false,\"error\":");
  w.str(code);
  if (path) { w.raw(",\"path\":"); w.str(path); }
  w.raw(",\"msg\":");
  w.str(msg);
  w.raw("}");
}

void ok_open(JsonWriter& w, long id) {
  w.raw("{\"id\":");
  w.num(id);
  w.raw(",\"ok\":true");
}

void color_hex(uint32_t c, char* out) { std::snprintf(out, 8, "#%06X", static_cast<unsigned>(c & 0xFFFFFF)); }

}  // namespace

size_t Protocol::handle_line(const char* line, size_t len, char* out, size_t cap) {
  JsonWriter w(out, cap);
  jsmn_parser parser;
  jsmn_init(&parser);
  const int n = jsmn_parse(&parser, line, len, g_tok, kMaxTokens);
  if (n < 1 || g_tok[0].type != JSMN_OBJECT) {
    error(w, 0, false, "bad_request", n == JSMN_ERROR_NOMEM ? "request too complex" : "invalid JSON");
    return w.size();
  }
  JsonView v(line, g_tok, n);

  int32_t id32 = 0;
  const int idt = v.find(0, "id");
  const bool has_id = idt >= 0 && v.get_int(idt, &id32);
  const long id = id32;
  if (!has_id) {
    error(w, 0, false, "bad_request", "id required");
    return w.size();
  }
  char cmd[24];
  const int ct = v.find(0, "cmd");
  if (ct < 0 || v.copy_string(ct, cmd, sizeof(cmd)) < 0) {
    error(w, id, true, "bad_request", "cmd required");
    return w.size();
  }

  // --- info -------------------------------------------------------------------------------
  if (!std::strcmp(cmd, "info")) {
    ok_open(w, id);
    w.raw(",\"name\":"); w.str(kDeviceName);
    w.raw(",\"fw\":"); w.str(kFwVersion);
    w.raw(",\"proto\":"); w.num(kProto);
    w.raw(",\"profiles\":"); w.num(store_.count());
    w.raw(",\"max_profiles\":"); w.num(static_cast<long>(limits::kMaxProfiles));
    w.raw(",\"free\":"); w.num(static_cast<long>(fs_.free_bytes()));
    w.raw(",\"icons\":[");
    for (uint8_t i = 0; i < kIconCount; ++i) {
      if (i) w.raw(",");
      w.str(kIconNames[i]);
    }
    w.raw("]}");

  // --- list -------------------------------------------------------------------------------
  } else if (!std::strcmp(cmd, "list")) {
    ok_open(w, id);
    w.raw(",\"active\":"); w.str(host_.active_profile_id());
    w.raw(",\"profiles\":[");
    for (uint8_t i = 0; i < store_.count(); ++i) {
      const ProfileMeta& m = store_.meta(i);
      char col[8];
      color_hex(m.color, col);
      if (i) w.raw(",");
      w.raw("{\"id\":"); w.str(m.id);
      w.raw(",\"name\":"); w.str(m.name);
      w.raw(",\"icon\":"); w.str(kIconNames[m.icon < kIconCount ? m.icon : 0]);
      w.raw(",\"color\":"); w.str(col);
      w.raw("}");
    }
    w.raw("]}");

  // --- get --------------------------------------------------------------------------------
  } else if (!std::strcmp(cmd, "get")) {
    char pid[limits::kIdMax + 2];
    const int pt = v.find(0, "profile");
    if (pt < 0 || v.copy_string(pt, pid, sizeof(pid)) < 0) {
      error(w, id, true, "bad_request", "profile (id string) required");
    } else {
      const int len2 = store_.get_raw(pid, g_file, limits::kMaxProfileBytes);
      if (len2 < 0) {
        error(w, id, true, "not_found", "no such profile");
      } else {
        ok_open(w, id);
        w.raw(",\"profile\":");
        w.raw(g_file, static_cast<size_t>(len2));
        w.raw("}");
      }
    }

  // --- put --------------------------------------------------------------------------------
  } else if (!std::strcmp(cmd, "put")) {
    const int pt = v.find(0, "profile");
    if (pt < 0 || !v.is_object(pt)) {
      error(w, id, true, "bad_request", "profile (object) required");
    } else {
      ParseError e;
      if (store_.put(v.raw(pt), v.raw_len(pt), &e)) {
        settings_save(fs_, &settings_);
        host_.profiles_changed();
        ok_open(w, id);
        w.raw("}");
      } else {
        error(w, id, true, "validation", e.msg, e.path);
      }
    }

  // --- delete -----------------------------------------------------------------------------
  } else if (!std::strcmp(cmd, "delete")) {
    char pid[limits::kIdMax + 2];
    const int pt = v.find(0, "profile");
    if (pt < 0 || v.copy_string(pt, pid, sizeof(pid)) < 0) {
      error(w, id, true, "bad_request", "profile (id string) required");
    } else if (store_.index_of(pid, std::strlen(pid)) < 0) {
      error(w, id, true, "not_found", "no such profile");
    } else if (!store_.remove(pid, std::strlen(pid))) {
      error(w, id, true, "failed", "cannot delete the last profile");
    } else {
      settings_save(fs_, &settings_);
      host_.profiles_changed();
      ok_open(w, id);
      w.raw("}");
    }

  // --- order ------------------------------------------------------------------------------
  } else if (!std::strcmp(cmd, "order")) {
    const int at = v.find(0, "ids");
    char ids[limits::kMaxProfiles][limits::kIdMax + 1] = {};
    bool good = at >= 0 && v.is_array(at) && v.at(at).size <= static_cast<int>(limits::kMaxProfiles);
    uint8_t count = 0;
    if (good) {
      int j = at + 1;
      for (int i = 0; i < v.at(at).size; ++i) {
        char tmp[limits::kIdMax + 2];
        if (v.copy_string(j, tmp, sizeof(tmp)) < 0 || std::strlen(tmp) > limits::kIdMax) { good = false; break; }
        std::strcpy(ids[count++], tmp);
        j = v.skip(j);
      }
    }
    if (!good) {
      error(w, id, true, "bad_request", "ids (array of profile ids) required");
    } else if (!store_.set_order(ids, count)) {
      error(w, id, true, "failed", "ids must list every profile exactly once");
    } else {
      settings_save(fs_, &settings_);
      host_.profiles_changed();
      ok_open(w, id);
      w.raw("}");
    }

  // --- settings ---------------------------------------------------------------------------
  } else if (!std::strcmp(cmd, "get_settings")) {
    char buf[1024];
    const int sl = settings_to_json(settings_, buf, sizeof(buf));
    ok_open(w, id);
    w.raw(",\"settings\":");
    w.raw(buf, sl > 0 ? static_cast<size_t>(sl) : 0);
    w.raw("}");

  } else if (!std::strcmp(cmd, "set_settings")) {
    const int st = v.find(0, "settings");
    char err[48];
    if (st < 0 || !v.is_object(st)) {
      error(w, id, true, "bad_request", "settings (object) required");
    } else if (!settings_apply_json(&settings_, v.raw(st), v.raw_len(st), false, err, sizeof(err))) {
      error(w, id, true, "validation", err);
    } else {
      settings_.dirty = true;
      host_.settings_changed();
      ok_open(w, id);
      w.raw("}");
    }

  // --- activate / test / bootloader / factory_reset ------------------------------------------
  } else if (!std::strcmp(cmd, "activate")) {
    char pid[limits::kIdMax + 2];
    const int pt = v.find(0, "profile");
    if (pt < 0 || v.copy_string(pt, pid, sizeof(pid)) < 0) {
      error(w, id, true, "bad_request", "profile (id string) required");
    } else if (!host_.activate_profile(pid, std::strlen(pid))) {
      error(w, id, true, "not_found", "no such profile");
    } else {
      ok_open(w, id);
      w.raw("}");
    }

  } else if (!std::strcmp(cmd, "test")) {
    bool on = false;
    const int ot = v.find(0, "on");
    if (ot < 0 || !v.get_bool(ot, &on)) {
      error(w, id, true, "bad_request", "on (boolean) required");
    } else {
      host_.set_remote_test(on);
      ok_open(w, id);
      w.raw("}");
    }

  } else if (!std::strcmp(cmd, "bootloader")) {
    ok_open(w, id);
    w.raw("}");
    host_.request_bootloader();  // the CDC layer reboots after flushing this reply

  } else if (!std::strcmp(cmd, "factory_reset")) {
    if (store_.factory_reset()) {
      settings_save(fs_, &settings_);
      host_.profiles_changed();
      host_.settings_changed();
      ok_open(w, id);
      w.raw("}");
    } else {
      error(w, id, true, "failed", "could not restore the default profiles");
    }

  } else {
    error(w, id, true, "unknown_cmd", cmd);
  }

  if (w.overflow()) {
    JsonWriter e(out, cap);
    error(e, id, true, "too_large", "response does not fit");
    return e.size();
  }
  return w.size();
}
