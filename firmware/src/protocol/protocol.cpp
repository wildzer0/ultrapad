/**
 * @file protocol.cpp
 * @brief See protocol.h.
 */
#include "protocol/protocol.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "protocol/base64.h"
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

namespace {

// An icon being uploaded in chunks: the web app sends `icon_put` with growing offsets, the last one commits it.
uint8_t g_upload[icons::kMaxData];
struct Upload {
    bool          active = false;
    char          id[icons::kIdMax + 1];
    icons::Format format = icons::Format::Mask;
    uint8_t       width = 0, height = 0;
    size_t        received = 0;
} g_upload_state;

const char* format_name(icons::Format format) {
    return format == icons::Format::Color ? "color" : "mask";
}

}  // namespace

// Icon commands (SPEC.md 7): icon_list, icon_put (chunked), icon_get (chunked), icon_delete.
void Protocol::handle_icon(const char* cmd, const JsonView& request, long id, JsonWriter& writer) {
    if (!icons_) {
        error(writer, id, true, "failed", "icons are not available on this build");
        return;
    }
    char       icon_id[icons::kIdMax + 2] = {};
    const int  id_token                   = request.find(0, "icon");
    const bool has_icon = id_token >= 0 && request.copy_string(id_token, icon_id, sizeof(icon_id)) >= 0;

    if (!std::strcmp(cmd, "icon_list")) {
        icons::View views[icons::kMaxSlots];
        const int   count = icons_->list(views, icons::kMaxSlots);
        ok_open(writer, id);
        writer.raw(",\"max\":");
        writer.num(icons::kMaxSlots);
        writer.raw(",\"icons\":[");
        for (int index = 0; index < count && index < icons::kMaxSlots; ++index) {
            if (index) writer.raw(",");
            writer.raw("{\"id\":");
            writer.str(views[index].id);
            writer.raw(",\"format\":");
            writer.str(format_name(views[index].format));
            writer.raw(",\"w\":");
            writer.num(views[index].width);
            writer.raw(",\"h\":");
            writer.num(views[index].height);
            writer.raw("}");
        }
        writer.raw("]}");
        return;
    }

    if (!has_icon || !icons::is_valid_id(icon_id, std::strlen(icon_id))) {
        error(writer, id, true, "bad_request", "icon (id of 1..12 a-z 0-9 - _) required", "icon");
        return;
    }

    if (!std::strcmp(cmd, "icon_delete")) {
        if (!icons_->remove(icon_id)) {
            error(writer, id, true, "not_found", "no such icon");
            return;
        }
        ok_open(writer, id);
        writer.raw("}");
        return;
    }

    if (!std::strcmp(cmd, "icon_get")) {
        icons::View view;
        int32_t     offset = 0, length = 2048;
        const int   offset_token = request.find(0, "offset");
        const int   length_token = request.find(0, "len");
        if (offset_token >= 0 && !request.get_int(offset_token, &offset)) offset = -1;
        if (length_token >= 0 && !request.get_int(length_token, &length)) length = -1;
        if (!icons_->find(icon_id, &view)) {
            error(writer, id, true, "not_found", "no such icon");
        } else if (offset < 0 || offset > view.size || length < 1 || length > 2048) {
            error(writer, id, true, "bad_request", "offset 0..size and len 1..2048 required");
        } else {
            const size_t chunk = std::min<size_t>(static_cast<size_t>(length), view.size - static_cast<size_t>(offset));
            char         text[base64::encoded_length(2048) + 1];
            const size_t chars = base64::encode(view.data + offset, chunk, text, sizeof(text) - 1);
            text[chars]        = '\0';
            ok_open(writer, id);
            writer.raw(",\"icon\":");
            writer.str(view.id);
            writer.raw(",\"format\":");
            writer.str(format_name(view.format));
            writer.raw(",\"w\":");
            writer.num(view.width);
            writer.raw(",\"h\":");
            writer.num(view.height);
            writer.raw(",\"total\":");
            writer.num(view.size);
            writer.raw(",\"offset\":");
            writer.num(offset);
            writer.raw(",\"data\":");
            writer.str(text);
            writer.raw("}");
        }
        return;
    }

    if (!std::strcmp(cmd, "icon_put")) {
        char      format_text[8] = {};
        int32_t   width = 0, height = 0, offset = 0;
        bool      last         = true;
        const int format_token = request.find(0, "format"), width_token = request.find(0, "w"),
                  height_token = request.find(0, "h"), offset_token = request.find(0, "offset"),
                  last_token = request.find(0, "last"), data_token = request.find(0, "data");
        if (format_token < 0 || request.copy_string(format_token, format_text, sizeof(format_text)) < 0 ||
            width_token < 0 || !request.get_int(width_token, &width) || height_token < 0 ||
            !request.get_int(height_token, &height) || data_token < 0 || !request.is_string(data_token) ||
            (offset_token >= 0 && !request.get_int(offset_token, &offset)) ||
            (last_token >= 0 && !request.get_bool(last_token, &last))) {
            error(writer, id, true, "bad_request", "icon, format, w, h and data required");
            return;
        }
        icons::Format format;
        if (!std::strcmp(format_text, "mask"))
            format = icons::Format::Mask;
        else if (!std::strcmp(format_text, "color"))
            format = icons::Format::Color;
        else {
            error(writer, id, true, "validation", "mask or color", "format");
            return;
        }
        if (width < 1 || width > icons::kMaxDim || height < 1 || height > icons::kMaxDim) {
            error(writer, id, true, "validation", "1..48", "w");
            return;
        }
        const size_t total = icons::data_size(format, static_cast<uint8_t>(width), static_cast<uint8_t>(height));
        if (offset == 0) {  // a new upload (replaces an abandoned one)
            g_upload_state        = Upload();
            g_upload_state.active = true;
            std::strcpy(g_upload_state.id, icon_id);
            g_upload_state.format = format;
            g_upload_state.width  = static_cast<uint8_t>(width);
            g_upload_state.height = static_cast<uint8_t>(height);
        } else if (!g_upload_state.active || std::strcmp(g_upload_state.id, icon_id) != 0 ||
                   g_upload_state.format != format || g_upload_state.width != width ||
                   g_upload_state.height != height || static_cast<size_t>(offset) != g_upload_state.received) {
            g_upload_state.active = false;
            error(writer, id, true, "validation", "chunk does not continue the upload (start again at offset 0)",
                  "offset");
            return;
        }
        const int decoded = base64::decode(request.raw(data_token), request.raw_len(data_token),
                                           g_upload + g_upload_state.received, total - g_upload_state.received);
        if (decoded < 0) {
            g_upload_state.active = false;
            error(writer, id, true, "validation", "data is not valid base64 or is longer than the icon", "data");
            return;
        }
        g_upload_state.received += static_cast<size_t>(decoded);
        if (last) {
            const bool complete   = g_upload_state.received == total;
            g_upload_state.active = false;
            if (!complete) {
                error(writer, id, true, "validation", "the icon is incomplete", "data");
                return;
            }
            if (!icons_->put(icon_id, format, static_cast<uint8_t>(width), static_cast<uint8_t>(height), g_upload,
                             total)) {
                error(writer, id, true, "failed", "could not store the icon (no free slot or flash error)");
                return;
            }
        }
        ok_open(writer, id);
        writer.raw("}");
        return;
    }

    error(writer, id, true, "unknown_cmd", cmd);
}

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
            if (meta.icon == kIconCustom) {
                char reference[kIconIdMax + 8];
                std::snprintf(reference, sizeof(reference), "custom:%s", meta.icon_id);
                writer.str(reference);
            } else {
                writer.str(kIconNames[meta.icon < kIconCount ? meta.icon : 0]);
            }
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

    } else if (!std::strncmp(cmd, "icon_", 5)) {
        handle_icon(cmd, request, id, writer);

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
