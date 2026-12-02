/**
 * @file profile_store.cpp
 * @brief See profile_store.h.
 */
#include "storage/profile_store.h"

#include <cstdio>
#include <cstring>

namespace {
// Static scratch buffers (a Profile is ~4 KB, the file buffer another 4 KB): no heap, no big stack frames. Core 0 only.
Profile g_scratch;                             // parsed profile used for validation and loading
char    g_file[limits::kMaxProfileBytes + 1];  // raw file contents
}  // namespace

// Profiles are stored one per file: /profiles/<id>.json. The id charset is checked by is_valid_profile_id() so it is safe as a file name.
void ProfileStore::path_for(const char* id, size_t len, char* out, size_t cap) {
    std::snprintf(out, cap, "/profiles/%.*s.json", static_cast<int>(len), id);
}

// Write the profiles embedded at build time (profiles/*.json -> defaults.h). Used on first boot and by factory reset.
bool ProfileStore::install_defaults() {
    bool ok = true;
    for (unsigned default_index = 0; default_index < kDefaultProfileCount; ++default_index) {
        ParseError parse_error;
        if (!put(kDefaultProfiles[default_index].json, kDefaultProfiles[default_index].len, &parse_error)) ok = false;
    }
    return ok;
}

// Rebuild the in-RAM list (id, name, icon, colour) from the files. Invalid files are ignored, not deleted.
// Order: first the order saved in settings (skipping profiles that no longer exist), then any new
// profile alphabetically by id. The resulting order is written back to the settings.
void ProfileStore::rebuild() {
    // 1) Read every valid profile file.
    static char names[limits::kMaxProfiles + 4][32];
    const int   name_count = fs_.list("/profiles", names, limits::kMaxProfiles + 4);
    ProfileMeta found[limits::kMaxProfiles];
    uint8_t     nfound = 0;
    for (int name_index = 0; name_index < name_count && nfound < limits::kMaxProfiles; ++name_index) {
        char path[64];
        std::snprintf(path, sizeof(path), "/profiles/%.31s", names[name_index]);
        const int len = fs_.read(path, g_file, limits::kMaxProfileBytes);
        if (len <= 0) continue;
        ParseError parse_error;
        if (!parse_profile(g_file, static_cast<size_t>(len), &g_scratch, &parse_error)) continue;
        ProfileMeta& meta = found[nfound++];
        std::strcpy(meta.id, g_scratch.id);
        std::strcpy(meta.name, g_scratch.name);
        meta.icon = g_scratch.icon;
        std::strcpy(meta.icon_id, g_scratch.icon_id);
        meta.color = g_scratch.color;
    }

    // 2) Order: saved order first (skipping missing ids), then the rest by id.
    bool used[limits::kMaxProfiles] = {};
    count_                          = 0;
    Settings before                 = settings_;
    for (uint8_t order_index = 0; order_index < settings_.norder; ++order_index) {
        for (uint8_t found_index = 0; found_index < nfound; ++found_index) {
            if (!used[found_index] && !std::strcmp(found[found_index].id, settings_.order[order_index])) {
                used[found_index] = true;
                meta_[count_++]   = found[found_index];
                break;
            }
        }
    }
    for (;;) {
        int best = -1;
        for (uint8_t found_index = 0; found_index < nfound; ++found_index) {
            if (!used[found_index] && (best < 0 || std::strcmp(found[found_index].id, found[best].id) < 0))
                best = found_index;
        }
        if (best < 0) break;
        used[best]      = true;
        meta_[count_++] = found[best];
    }

    // 3) Write the order back to the settings (marks dirty only if it changed).
    settings_.norder = count_;
    for (uint8_t profile_index = 0; profile_index < count_; ++profile_index)
        std::strcpy(settings_.order[profile_index], meta_[profile_index].id);
    if (before.norder != settings_.norder || std::memcmp(before.order, settings_.order, sizeof(before.order)) != 0) {
        settings_.dirty = true;
    }
}

// Scan; if there is nothing usable (first boot or wiped flash) install the defaults.
void ProfileStore::begin() {
    rebuild();
    if (count_ == 0) {
        install_defaults();
        rebuild();
    }
}

int ProfileStore::index_of(const char* id, size_t len) const {
    for (uint8_t profile_index = 0; profile_index < count_; ++profile_index) {
        if (std::strlen(meta_[profile_index].id) == len && !std::memcmp(meta_[profile_index].id, id, len))
            return profile_index;
    }
    return -1;
}

// Parse profile #index into `out`. Fails (false) if the file vanished or no longer validates.
bool ProfileStore::load(uint8_t index, Profile* out) {
    if (index >= count_) return false;
    char path[64];
    path_for(meta_[index].id, std::strlen(meta_[index].id), path, sizeof(path));
    const int len = fs_.read(path, g_file, limits::kMaxProfileBytes);
    if (len <= 0) return false;
    return parse_profile(g_file, static_cast<size_t>(len), out, nullptr);
}

// Raw JSON of a profile, exactly as stored (for the `get` command).
int ProfileStore::get_raw(const char* id, char* buf, size_t cap) {
    char path[64];
    path_for(id, std::strlen(id), path, sizeof(path));
    return fs_.read(path, buf, cap);
}

// Validate, then save. Validation comes FIRST: an invalid profile never reaches the flash and the
// stored one stays untouched. A new id is appended to the end of the order. Limit: kMaxProfiles.
bool ProfileStore::put(const char* json, size_t len, ParseError* err) {
    if (!parse_profile(json, len, &g_scratch, err)) return false;
    const bool exists = index_of(g_scratch.id, std::strlen(g_scratch.id)) >= 0;
    if (!exists && count_ >= limits::kMaxProfiles) {
        if (err) {
            std::snprintf(err->path, sizeof(err->path), "id");
            std::snprintf(err->msg, sizeof(err->msg), "too many profiles (max 16)");
        }
        return false;
    }
    char path[64];
    path_for(g_scratch.id, std::strlen(g_scratch.id), path, sizeof(path));
    if (!fs_.write(path, json, len)) {
        if (err) {
            err->path[0] = '\0';
            std::snprintf(err->msg, sizeof(err->msg), "storage write error (code %d)", fs_.last_error());
        }
        return false;
    }
    if (!exists) {  // new profile: goes to the end of the list
        ProfileMeta& meta = meta_[count_++];
        std::strcpy(meta.id, g_scratch.id);
        settings_.dirty = true;
        std::strcpy(settings_.order[settings_.norder++], g_scratch.id);
    }
    const int    profile_position = index_of(g_scratch.id, std::strlen(g_scratch.id));
    ProfileMeta& meta             = meta_[profile_position];
    std::strcpy(meta.id, g_scratch.id);
    std::strcpy(meta.name, g_scratch.name);
    meta.icon = g_scratch.icon;
    std::strcpy(meta.icon_id, g_scratch.icon_id);
    meta.color = g_scratch.color;
    return true;
}

// Delete a profile file. The last remaining profile cannot be deleted: the pad always needs one.
bool ProfileStore::remove(const char* id, size_t len) {
    const int profile_position = index_of(id, len);
    if (profile_position < 0 || count_ <= 1) return false;
    char path[64];
    path_for(id, len, path, sizeof(path));
    if (!fs_.remove(path)) return false;
    for (uint8_t profile_index = static_cast<uint8_t>(profile_position); profile_index + 1 < count_; ++profile_index)
        meta_[profile_index] = meta_[profile_index + 1];
    --count_;
    settings_.norder = count_;
    for (uint8_t profile_index = 0; profile_index < count_; ++profile_index)
        std::strcpy(settings_.order[profile_index], meta_[profile_index].id);
    settings_.dirty = true;
    return true;
}

// Reorder: `ids` must be a permutation of the existing ids (same count, no unknown, no duplicates).
bool ProfileStore::set_order(const char (*ids)[limits::kIdMax + 1], uint8_t id_count) {
    if (id_count != count_) return false;
    ProfileMeta next[limits::kMaxProfiles];
    bool        used[limits::kMaxProfiles] = {};
    for (uint8_t id_index = 0; id_index < id_count; ++id_index) {
        const int profile_position = index_of(ids[id_index], std::strlen(ids[id_index]));
        if (profile_position < 0 || used[profile_position]) return false;  // unknown or duplicated id
        used[profile_position] = true;
        next[id_index]         = meta_[profile_position];
    }
    for (uint8_t id_index = 0; id_index < id_count; ++id_index) {
        meta_[id_index] = next[id_index];
        std::strcpy(settings_.order[id_index], meta_[id_index].id);
    }
    settings_.norder = id_count;
    settings_.dirty  = true;
    return true;
}

// Delete every profile, forget the active one, reinstall the defaults. Settings (OS, layout...) are kept.
bool ProfileStore::factory_reset() {
    static char names[limits::kMaxProfiles + 4][32];
    const int   name_count = fs_.list("/profiles", names, limits::kMaxProfiles + 4);
    for (int name_index = 0; name_index < name_count; ++name_index) {
        char path[64];
        std::snprintf(path, sizeof(path), "/profiles/%.31s", names[name_index]);
        fs_.remove(path);
    }
    count_              = 0;
    settings_.norder    = 0;
    settings_.active[0] = '\0';
    const bool ok       = install_defaults();
    rebuild();
    settings_.dirty = true;
    return ok;
}
