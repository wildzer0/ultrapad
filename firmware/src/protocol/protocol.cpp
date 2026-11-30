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

// Static buffers: the protocol never allocates. jsmn needs one token per JSON value; a 4 KB profile
// inside a `put` request needs about 900, 1100 leaves headroom. Not thread-safe: core 0 only.
constexpr int kMaxTokens = 1100;  // a 4 KB profile inside a request needs ~900
jsmntok_t     g_tok[kMaxTokens];
char          g_file[limits::kMaxProfileBytes + 1];

// Error reply: {"id":..,"ok":false,"error":<code>,"path":<field>,"msg":<text>}.
// Codes: bad_request, unknown_cmd, not_found, validation, failed, too_large (SPEC.md 7).
void error(JsonWriter& writer, long id, bool has_id, const char* code, const char* msg, const char* path = nullptr) {
    writer.raw("{");
    if (has_id) {
        writer.raw("\"id\":");
        writer.num(id);
        writer.raw(",");
    }
    writer.raw("\"ok\":false,\"error\":");
    writer.str(code);
    if (path) {
        writer.raw(",\"path\":");
        writer.str(path);
    }
    writer.raw(",\"msg\":");
    writer.str(msg);
    writer.raw("}");
}

// Start a success reply WITHOUT the closing brace, so the caller appends its own fields.
void ok_open(JsonWriter& writer, long id) {
    writer.raw("{\"id\":");
    writer.num(id);
    writer.raw(",\"ok\":true");
}

void color_hex(uint32_t rgb, char* out) {
    std::snprintf(out, 8, "#%06X", static_cast<unsigned>(rgb & 0xFFFFFF));
}

}  // namespace

// One request line in, one reply line out (no trailing newline). The id is echoed so the client can
// match replies to requests. Every command below follows the same shape: validate the arguments,
// call the store/host, write the reply. To ADD a command: add a branch here, document it in
// SPEC.md section 7, and add it to webapp/src/protocol/client.ts, tools/macropad.py and the
// simulator tests (and bump kProto if it changes the meaning of an existing one).
size_t Protocol::handle_line(const char* line, size_t len, char* out, size_t cap) {
    JsonWriter  writer(out, cap);
    jsmn_parser parser;
    jsmn_init(&parser);
    const int token_count = jsmn_parse(&parser, line, len, g_tok, kMaxTokens);
    if (token_count < 1 || g_tok[0].type != JSMN_OBJECT) {
        error(writer, 0, false, "bad_request",
              token_count == JSMN_ERROR_NOMEM ? "request too complex" : "invalid JSON");
        return writer.size();
    }
    JsonView request(line, g_tok, token_count);

    int32_t    id32     = 0;
    const int  id_token = request.find(0, "id");
    const bool has_id   = id_token >= 0 && request.get_int(id_token, &id32);
    const long id       = id32;
    // No id, no way to answer: reply anyway with id 0 so the client sees the problem.
    if (!has_id) {
        error(writer, 0, false, "bad_request", "id required");
        return writer.size();
    }
    char      cmd[24];
    const int cmd_token = request.find(0, "cmd");
    if (cmd_token < 0 || request.copy_string(cmd_token, cmd, sizeof(cmd)) < 0) {
        error(writer, id, true, "bad_request", "cmd required");
        return writer.size();
    }

    // --- info -------------------------------------------------------------------------------
    if (!std::strcmp(cmd, "info")) {
        ok_open(writer, id);
        writer.raw(",\"name\":");
        writer.str(kDeviceName);
        writer.raw(",\"fw\":");
        writer.str(kFwVersion);
        writer.raw(",\"proto\":");
        writer.num(kProto);
        writer.raw(",\"profiles\":");
        writer.num(store_.count());
        writer.raw(",\"max_profiles\":");
        writer.num(static_cast<long>(limits::kMaxProfiles));
        writer.raw(",\"free\":");
        writer.num(static_cast<long>(fs_.free_bytes()));
        writer.raw(",\"icons\":[");
        for (uint8_t icon_index = 0; icon_index < kIconCount; ++icon_index) {
            if (icon_index) writer.raw(",");
            writer.str(kIconNames[icon_index]);
        }
        writer.raw("]}");

        // --- list -------------------------------------------------------------------------------
    } else if (!std::strcmp(cmd, "list")) {
        ok_open(writer, id);
        writer.raw(",\"active\":");
        writer.str(host_.active_profile_id());
        writer.raw(",\"profiles\":[");
        for (uint8_t profile_index = 0; profile_index < store_.count(); ++profile_index) {
            const ProfileMeta& meta = store_.meta(profile_index);
            char               color_text[8];
            color_hex(meta.color, color_text);
            if (profile_index) writer.raw(",");
            writer.raw("{\"id\":");
            writer.str(meta.id);
            writer.raw(",\"name\":");
            writer.str(meta.name);
            writer.raw(",\"icon\":");
            writer.str(kIconNames[meta.icon < kIconCount ? meta.icon : 0]);
            writer.raw(",\"color\":");
            writer.str(color_text);
            writer.raw("}");
        }
        writer.raw("]}");

        // --- get --------------------------------------------------------------------------------
    } else if (!std::strcmp(cmd, "get")) {
        char      profile_id[limits::kIdMax + 2];
        const int profile_token = request.find(0, "profile");
        if (profile_token < 0 || request.copy_string(profile_token, profile_id, sizeof(profile_id)) < 0) {
            error(writer, id, true, "bad_request", "profile (id string) required");
        } else {
            // The stored JSON is sent back verbatim (no re-serialisation), so what the web app wrote is what it reads.
            const int len2 = store_.get_raw(profile_id, g_file, limits::kMaxProfileBytes);
            if (len2 < 0) {
                error(writer, id, true, "not_found", "no such profile");
            } else {
                ok_open(writer, id);
                writer.raw(",\"profile\":");
                writer.raw(g_file, static_cast<size_t>(len2));
                writer.raw("}");
            }
        }

        // --- put --------------------------------------------------------------------------------
        // put: parse + validate + save atomically. A rejected profile leaves the stored one untouched.
    } else if (!std::strcmp(cmd, "put")) {
        const int profile_token = request.find(0, "profile");
        if (profile_token < 0 || !request.is_object(profile_token)) {
            error(writer, id, true, "bad_request", "profile (object) required");
        } else {
            ParseError parse_error;
            if (store_.put(request.raw(profile_token), request.raw_len(profile_token), &parse_error)) {
                settings_save(fs_, &settings_);
                host_.profiles_changed();
                ok_open(writer, id);
                writer.raw("}");
            } else {
                error(writer, id, true, "validation", parse_error.msg, parse_error.path);
            }
        }

        // --- delete -----------------------------------------------------------------------------
    } else if (!std::strcmp(cmd, "delete")) {
        char      profile_id[limits::kIdMax + 2];
        const int profile_token = request.find(0, "profile");
        if (profile_token < 0 || request.copy_string(profile_token, profile_id, sizeof(profile_id)) < 0) {
            error(writer, id, true, "bad_request", "profile (id string) required");
        } else if (store_.index_of(profile_id, std::strlen(profile_id)) < 0) {
            error(writer, id, true, "not_found", "no such profile");
        } else if (!store_.remove(profile_id, std::strlen(profile_id))) {
            error(writer, id, true, "failed", "cannot delete the last profile");
        } else {
            settings_save(fs_, &settings_);
            host_.profiles_changed();
            ok_open(writer, id);
            writer.raw("}");
        }

        // --- order ------------------------------------------------------------------------------
    } else if (!std::strcmp(cmd, "order")) {
        const int ids_token                                     = request.find(0, "ids");
        char      ids[limits::kMaxProfiles][limits::kIdMax + 1] = {};
        // order must list EVERY profile exactly once (checked in ProfileStore::set_order).
        bool    good  = ids_token >= 0 && request.is_array(ids_token) &&
                        request.at(ids_token).size <= static_cast<int>(limits::kMaxProfiles);
        uint8_t count = 0;
        if (good) {
            int id_cursor = ids_token + 1;
            for (int id_index = 0; id_index < request.at(ids_token).size; ++id_index) {
                char id_text[limits::kIdMax + 2];
                if (request.copy_string(id_cursor, id_text, sizeof(id_text)) < 0 ||
                    std::strlen(id_text) > limits::kIdMax) {
                    good = false;
                    break;
                }
                std::strcpy(ids[count++], id_text);
                id_cursor = request.skip(id_cursor);
            }
        }
        if (!good) {
            error(writer, id, true, "bad_request", "ids (array of profile ids) required");
        } else if (!store_.set_order(ids, count)) {
            error(writer, id, true, "failed", "ids must list every profile exactly once");
        } else {
            settings_save(fs_, &settings_);
            host_.profiles_changed();
            ok_open(writer, id);
            writer.raw("}");
        }

        // --- settings ---------------------------------------------------------------------------
    } else if (!std::strcmp(cmd, "get_settings")) {
        char      buf[1024];
        const int settings_length = settings_to_json(settings_, buf, sizeof(buf));
        ok_open(writer, id);
        writer.raw(",\"settings\":");
        writer.raw(buf, settings_length > 0 ? static_cast<size_t>(settings_length) : 0);
        writer.raw("}");

    } else if (!std::strcmp(cmd, "set_settings")) {
        const int settings_token = request.find(0, "settings");
        char      err[48];
        if (settings_token < 0 || !request.is_object(settings_token)) {
            error(writer, id, true, "bad_request", "settings (object) required");
        } else if (!settings_apply_json(&settings_, request.raw(settings_token), request.raw_len(settings_token), false,
                                        err, sizeof(err))) {
            error(writer, id, true, "validation", err);
        } else {
            settings_.dirty = true;
            host_.settings_changed();
            ok_open(writer, id);
            writer.raw("}");
        }

        // --- activate / test / bootloader / factory_reset ------------------------------------------
    } else if (!std::strcmp(cmd, "activate")) {
        char      profile_id[limits::kIdMax + 2];
        const int profile_token = request.find(0, "profile");
        if (profile_token < 0 || request.copy_string(profile_token, profile_id, sizeof(profile_id)) < 0) {
            error(writer, id, true, "bad_request", "profile (id string) required");
        } else if (!host_.activate_profile(profile_id, std::strlen(profile_id))) {
            error(writer, id, true, "not_found", "no such profile");
        } else {
            ok_open(writer, id);
            writer.raw("}");
        }

    } else if (!std::strcmp(cmd, "test")) {
        bool      enabled       = false;
        const int enabled_token = request.find(0, "on");
        if (enabled_token < 0 || !request.get_bool(enabled_token, &enabled)) {
            error(writer, id, true, "bad_request", "on (boolean) required");
        } else {
            host_.set_remote_test(enabled);
            ok_open(writer, id);
            writer.raw("}");
        }

    } else if (!std::strcmp(cmd, "bootloader")) {
        ok_open(writer, id);
        writer.raw("}");
        // Reboot into the UF2 bootloader. Only a REQUEST: the CDC layer reboots after the reply is flushed.
        host_.request_bootloader();  // the CDC layer reboots after flushing this reply

    } else if (!std::strcmp(cmd, "factory_reset")) {
        if (store_.factory_reset()) {
            settings_save(fs_, &settings_);
            host_.profiles_changed();
            host_.settings_changed();
            ok_open(writer, id);
            writer.raw("}");
        } else {
            error(writer, id, true, "failed", "could not restore the default profiles");
        }

    } else {
        error(writer, id, true, "unknown_cmd", cmd);
    }

    // The reply did not fit the output buffer: send a short error instead of a truncated JSON.
    if (writer.overflow()) {
        JsonWriter short_writer(out, cap);
        error(short_writer, id, true, "too_large", "response does not fit");
        return short_writer.size();
    }
    return writer.size();
}
