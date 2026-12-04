/**
 * @file profile.h
 * @brief In-memory profile (SPEC.md 5.2) with fixed capacities.
 *
 * WHERE TO TOUCH: capacities (labels, steps, text pool) are constants below;
 * keep them in sync with schema/profile.schema.json.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "actions/action.h"
#include "config.h"

namespace limits {
constexpr size_t kIdMax           = 23;
constexpr size_t kNameMax         = 16;
constexpr size_t kLabelMax        = 10;
constexpr size_t kMaxSteps        = 64;   ///< total Seq steps in one profile
constexpr size_t kPoolSize        = 512;  ///< text and profile-id strings
constexpr size_t kMaxProfiles     = 16;
constexpr size_t kMaxProfileBytes = 4096;
constexpr size_t kMaxSeqLen       = 24;   ///< steps in a single Seq
constexpr size_t kMaxTextLen      = 120;  ///< characters in a single Text action
constexpr size_t kMaxCombos       = 6;    ///< key pairs per profile that act as one key (SPEC.md 5.2)
}  // namespace limits

/** Names of the built-in icons; the index is stored in Profile::icon. */
constexpr const char* kIconNames[] = {
    "keyboard", "bug",  "play", "pause",    "step-over", "step-into", "step-out", "stop",   "breakpoint", "media",
    "window",   "code", "home", "settings", "edit",      "copy",      "star",     "volume", "terminal",
};
constexpr uint8_t kIconCount    = sizeof(kIconNames) / sizeof(kIconNames[0]);
constexpr uint8_t kIconSettings = 13;  ///< index of "settings" in kIconNames (the menu entry of the profile selector)
/** Profile::icon / KeyBinding::icon values beyond the built-in names. */
constexpr uint8_t kIconCustom = 0xFF;  ///< a user icon, named by `icon_id` (see storage/icon_store.h)
constexpr uint8_t kIconNone   = 0xFE;  ///< a key without an icon
constexpr size_t  kIconIdMax  = 12;    ///< icons::kIdMax

struct KeyBinding {
    char   label[limits::kLabelMax + 1] = {};
    Action tap, hold, fn;
    Action tap2, tap3;  ///< double and triple tap (optional)
    /// Optional names of the other actions, shown instead of the automatic description ("Rect" rather than "R")
    char     hold_label[limits::kLabelMax + 1] = {}, tap2_label[limits::kLabelMax + 1] = {};
    char     tap3_label[limits::kLabelMax + 1] = {}, fn_label[limits::kLabelMax + 1] = {};
    uint8_t  icon                    = kIconNone;  ///< built-in index, kIconCustom or kIconNone
    char     icon_id[kIconIdMax + 1] = {};         ///< the user icon when icon == kIconCustom
    bool     has_color               = false;      ///< `color` is set (otherwise the profile colour is used)
    uint32_t color                   = 0;          ///< 0xRRGGBB
};

/** Two keys pressed together (0-based indices, a != b) run `action` instead of their own. */
struct Combo {
    uint8_t key_a = 0, key_b = 0;
    Action  action;
};

struct EncoderBinding {
    char   label[limits::kLabelMax + 1] = {};
    Action cw, ccw, click;
};

struct Profile {
    char           id[limits::kIdMax + 1]     = {};
    char           name[limits::kNameMax + 1] = {};
    uint8_t        icon                       = 0;         ///< index into kIconNames, or kIconCustom
    char           icon_id[kIconIdMax + 1]    = {};        ///< the user icon when icon == kIconCustom
    uint32_t       color                      = 0x4C8DFF;  ///< 0xRRGGBB
    bool           trigger_release = false;  ///< "trigger": "release": keys fire when released, with a preview
    KeyBinding     keys[cfg::kKeyCount];
    EncoderBinding encoder;
    Combo          combos[limits::kMaxCombos];
    uint8_t        ncombos = 0;
    Action         steps[limits::kMaxSteps];
    uint8_t        nsteps                  = 0;
    char           pool[limits::kPoolSize] = {};
    uint16_t       pool_used               = 0;
};

/** Short description used for lists and the selector (no actions). */
struct ProfileMeta {
    char     id[limits::kIdMax + 1]     = {};
    char     name[limits::kNameMax + 1] = {};
    uint8_t  icon                       = 0;
    char     icon_id[kIconIdMax + 1]    = {};
    uint32_t color                      = 0;
};

/** @return index of `name` in kIconNames, or -1. */
int icon_from_name(const char* name, size_t len);
