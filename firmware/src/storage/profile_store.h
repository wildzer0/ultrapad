/**
 * @file profile_store.h
 * @brief All profiles on the file system: list, load, save, delete, order, reset.
 *
 * Files: /profiles/<id>.json (the validated JSON as received, minified).
 * The display order lives in Settings::order; this class keeps it consistent
 * with the files that really exist.
 *
 * Pure logic on top of Storage: unit-tested with an in-memory file system.
 * Core 0 only (it uses static scratch buffers, no allocation).
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "storage/defaults.h"
#include "storage/profile.h"
#include "storage/profile_parser.h"
#include "storage/settings.h"
#include "storage/storage.h"

class ProfileStore {
public:
    ProfileStore(Storage& storage, Settings& settings) : fs_(storage), settings_(settings) {}

    /**
   * Scan the file system, drop invalid files from the list, install the default
   * profiles if there is none, and rebuild the order. Call once at boot after
   * settings_load().
   */
    void begin();

    uint8_t            count() const { return count_; }
    const ProfileMeta& meta(uint8_t index) const { return meta_[index]; }
    /** @return index (in display order) of profile `id`, or -1. */
    int index_of(const char* id, size_t len) const;

    /** Parse profile number `index` (display order) into `out`. */
    bool load(uint8_t index, Profile* out);

    /** Copy the raw JSON of profile `id` into buf. @return bytes or -1. */
    int get_raw(const char* id, char* buf, size_t cap);

    /**
   * Validate and save a profile (creates or replaces by id).
   * @return false on validation error (err filled) or storage error / limit reached
   */
    bool put(const char* json, size_t len, ParseError* err);

    /** Delete a profile. The last remaining profile cannot be deleted. */
    bool remove(const char* id, size_t len);

    /** Set the display order. `ids` must be a permutation of the existing ids. */
    bool set_order(const char (*ids)[limits::kIdMax + 1], uint8_t id_count);

    /** Delete every profile and install the defaults again. */
    bool factory_reset();

private:
    bool        install_defaults();
    void        rebuild();
    static void path_for(const char* id, size_t len, char* out, size_t cap);

    Storage&    fs_;
    Settings&   settings_;
    ProfileMeta meta_[limits::kMaxProfiles];
    uint8_t     count_ = 0;
};
