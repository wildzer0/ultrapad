/**
 * @file profile_parser.cpp
 * @brief See profile_parser.h.
 */
#include "storage/profile_parser.h"

#include <cstdio>
#include <cstring>

#include "config.h"
#include "storage/icon_store.h"
#include "storage/json_view.h"

namespace {

// 4 KB of JSON never needs more than ~900 tokens in practice; 1024 leaves headroom.
constexpr int kMaxTokens = 1024;
// Static token array: parsing never allocates. Core 0 only (shared with nothing else, not reentrant).
jsmntok_t g_tokens[kMaxTokens];

// Parsing context passed down the recursive-descent functions: the JSON view, the profile being filled and where to report the first error.
struct Ctx {
    JsonView*   view;
    Profile*    profile;
    ParseError* err;
};

// Record the FIRST problem (JSON path + message, e.g. "keys[3].tap.keys: invalid key combination")
// and return false so callers can `return fail(...)`. The web app shows the path next to the field.
bool fail(Ctx& context, const char* path, const char* msg) {
    if (context.err) {
        std::snprintf(context.err->path, sizeof(context.err->path), "%s", path);
        std::snprintf(context.err->msg, sizeof(context.err->msg), "%s", msg);
    }
    return false;
}

/** Copy a required string field of `obj` into dst. */
bool get_str(Ctx& context, int obj, const char* key, const char* path, char* dst, size_t cap, bool required) {
    const int token = context.view->find(obj, key);
    char      sub[96];
    std::snprintf(sub, sizeof(sub), "%s%s%s", path, path[0] ? "." : "", key);
    if (token < 0) {
        if (required) return fail(context, sub, "missing field");
        dst[0] = '\0';
        return true;
    }
    if (!context.view->is_string(token)) return fail(context, sub, "must be a string");
    if (context.view->copy_string(token, dst, cap) < 0) return fail(context, sub, "too long");
    return true;
}

/** Append a string to the pool. @return false if full. */
// Strings (texts, profile ids) live in one fixed pool inside the Profile; an action stores only offset+length.
bool pool_add(Profile* profile, const char* text, size_t length, uint16_t* off) {
    if (profile->pool_used + length > limits::kPoolSize) return false;
    std::memcpy(profile->pool + profile->pool_used, text, length);
    *off               = profile->pool_used;
    profile->pool_used = static_cast<uint16_t>(profile->pool_used + length);
    return true;
}

// Forward declaration: seq steps are themselves actions.
bool parse_action(Ctx& context, int token, const char* path, Action* out, bool in_seq);

// A sequence is stored as a slice of the profile-wide steps[] array (off = first step, len = count).
// Slots are reserved BEFORE parsing the steps; the limits are kMaxSeqLen steps per seq and kMaxSteps per profile.
// Optional "repeat" (2..255 rounds) or "loop" ("toggle": runs until the key is pressed again; "held": runs while the
// key is held) - exclusive, because a loop has no end to count.
bool parse_seq(Ctx& context, int obj, const char* path, Action* out) {
    const int steps_token = context.view->find(obj, "steps");
    char      sub[96];
    std::snprintf(sub, sizeof(sub), "%s.steps", path);
    if (steps_token < 0 || !context.view->is_array(steps_token)) return fail(context, sub, "steps must be an array");
    const int step_count = context.view->at(steps_token).size;
    if (step_count < 1 || step_count > static_cast<int>(limits::kMaxSeqLen)) return fail(context, sub, "1..24 steps");
    if (context.profile->nsteps + step_count > static_cast<int>(limits::kMaxSteps))
        return fail(context, sub, "too many steps in profile");

    const uint8_t first     = context.profile->nsteps;
    context.profile->nsteps = static_cast<uint8_t>(context.profile->nsteps + step_count);  // reserve before filling
    int step_cursor         = steps_token + 1;
    for (int step_index = 0; step_index < step_count; ++step_index) {
        char step_path[112];
        std::snprintf(step_path, sizeof(step_path), "%s[%d]", sub, step_index);
        if (!parse_action(context, step_cursor, step_path, &context.profile->steps[first + step_index], true))
            return false;
        step_cursor = context.view->skip(step_cursor);
    }
    out->type              = ActionType::Seq;
    out->off               = first;
    out->len               = static_cast<uint16_t>(step_count);
    out->amount            = 1;
    const int repeat_token = context.view->find(obj, "repeat");
    const int loop_token   = context.view->find(obj, "loop");
    if (repeat_token >= 0 && loop_token >= 0) return fail(context, path, "use either repeat or loop");
    if (repeat_token >= 0) {
        int32_t repeat = 0;
        std::snprintf(sub, sizeof(sub), "%s.repeat", path);
        if (!context.view->get_int(repeat_token, &repeat) || repeat < 1 || repeat > 255)
            return fail(context, sub, "integer 1..255");
        out->amount = static_cast<int16_t>(repeat);
    }
    if (loop_token >= 0) {
        std::snprintf(sub, sizeof(sub), "%s.loop", path);
        if (context.view->str_equals(loop_token, "toggle"))
            out->sub = static_cast<uint8_t>(SeqLoop::Toggle);
        else if (context.view->str_equals(loop_token, "held"))
            out->sub = static_cast<uint8_t>(SeqLoop::Held);
        else
            return fail(context, sub, "toggle or held");
    }
    return true;
}

// Exactly one of scroll / hscroll / click; scroll values are small signed numbers sent as HID wheel ticks.
bool parse_mouse(Ctx& context, int obj, const char* path, Action* out) {
    char    sub[96];
    int32_t amount = 0;
    int     token  = context.view->find(obj, "scroll");
    if (token >= 0) {
        std::snprintf(sub, sizeof(sub), "%s.scroll", path);
        if (!context.view->get_int(token, &amount) || amount < -127 || amount > 127)
            return fail(context, sub, "integer -127..127");
        out->sub    = static_cast<uint8_t>(MouseKind::Scroll);
        out->amount = static_cast<int16_t>(amount);
        return true;
    }
    token = context.view->find(obj, "hscroll");
    if (token >= 0) {
        std::snprintf(sub, sizeof(sub), "%s.hscroll", path);
        if (!context.view->get_int(token, &amount) || amount < -127 || amount > 127)
            return fail(context, sub, "integer -127..127");
        out->sub    = static_cast<uint8_t>(MouseKind::HScroll);
        out->amount = static_cast<int16_t>(amount);
        return true;
    }
    token = context.view->find(obj, "click");
    std::snprintf(sub, sizeof(sub), "%s.click", path);
    if (token < 0) return fail(context, path, "mouse needs scroll, hscroll or click");
    out->sub = static_cast<uint8_t>(MouseKind::Click);
    if (context.view->str_equals(token, "left"))
        out->code = kMouseLeft;
    else if (context.view->str_equals(token, "right"))
        out->code = kMouseRight;
    else if (context.view->str_equals(token, "middle"))
        out->code = kMouseMiddle;
    else
        return fail(context, sub, "left, right or middle");
    return true;
}

// {"type":"timer","op":"toggle|start|pause|reset","mode":"pomodoro","seconds":300}. `op` is required; `mode` and
// `seconds` are optional and exclusive (neither = use the preset chosen on the pad's Timer screen). The codes
// stored in Action::sub are the values of Timer::Op (app/timer.h).
bool parse_timer(Ctx& context, int obj, const char* path, Action* out) {
    char sub[96];
    char text[12];
    if (!get_str(context, obj, "op", path, text, sizeof(text), true)) return false;
    std::snprintf(sub, sizeof(sub), "%s.op", path);
    uint8_t op = 0;
    if (!std::strcmp(text, "toggle"))
        op = 0;
    else if (!std::strcmp(text, "start"))
        op = 1;
    else if (!std::strcmp(text, "pause"))
        op = 2;
    else if (!std::strcmp(text, "reset"))
        op = 3;
    else
        return fail(context, sub, "toggle, start, pause or reset");
    out->type = ActionType::Timer;
    out->sub  = op;

    const int mode_token    = context.view->find(obj, "mode");
    const int seconds_token = context.view->find(obj, "seconds");
    if (mode_token >= 0 && seconds_token >= 0) return fail(context, path, "use either mode or seconds");
    if (mode_token >= 0) {
        std::snprintf(sub, sizeof(sub), "%s.mode", path);
        if (!context.view->is_string(mode_token) || context.view->copy_string(mode_token, text, sizeof(text)) < 0 ||
            std::strcmp(text, "pomodoro") != 0)
            return fail(context, sub, "only \"pomodoro\"");
        out->amount = 1;
    }
    if (seconds_token >= 0) {
        std::snprintf(sub, sizeof(sub), "%s.seconds", path);
        int32_t seconds = 0;
        if (!context.view->get_int(seconds_token, &seconds) || seconds < 1 ||
            seconds > static_cast<int32_t>(cfg::kTimerMaxS))
            return fail(context, sub, "integer 1..43200");
        out->code = static_cast<uint16_t>(seconds);
    }
    return true;
}

// "icon": a built-in name (kIconNames) or "custom:<id>" (a user icon, see storage/icon_store.h). Optional.
bool parse_icon_ref(Ctx& context, int obj, const char* path, uint8_t* icon, char* icon_id) {
    char text[24];
    if (!get_str(context, obj, "icon", path, text, sizeof(text), false)) return false;
    if (text[0] == '\0') return true;
    char sub[48];
    std::snprintf(sub, sizeof(sub), "%s%sicon", path, path[0] ? "." : "");
    if (!std::strncmp(text, "custom:", 7)) {
        if (!icons::is_valid_id(text + 7, std::strlen(text + 7)))
            return fail(context, sub, "custom:<1..12 of a-z 0-9 - _>");
        *icon = kIconCustom;
        std::strcpy(icon_id, text + 7);
        return true;
    }
    const int position = icon_from_name(text, std::strlen(text));
    if (position < 0) return fail(context, sub, "unknown icon");
    *icon = static_cast<uint8_t>(position);
    return true;
}

// Parse one action object. To ADD an action type: a new branch here, a new ActionType (action.h), a
// case in Executor::press (and step), describe.cpp, schema/profile.schema.json, the web app model,
// and the tests. `in_seq` restricts the types: no nested seq, and `delay` only inside a seq.
bool parse_action(Ctx& context, int token, const char* path, Action* out, bool in_seq) {
    *out = Action();
    if (!context.view->is_object(token)) return fail(context, path, "must be an object");
    char type[12];
    char sub[96];
    if (!get_str(context, token, "type", path, type, sizeof(type), true)) return false;
    std::snprintf(sub, sizeof(sub), "%s.type", path);

    if (!std::strcmp(type, "none")) {
        out->type = ActionType::None;
        return true;
    }

    if (!std::strcmp(type, "keys")) {
        char combo_text[64];
        if (!get_str(context, token, "keys", path, combo_text, sizeof(combo_text), true)) return false;
        hidkeys::KeyCombo combo;
        if (!hidkeys::parse_combo(combo_text, std::strlen(combo_text), &combo)) {
            std::snprintf(sub, sizeof(sub), "%s.keys", path);
            return fail(context, sub, "invalid key combination");
        }
        out->type  = ActionType::Keys;
        out->mods  = combo.mods;
        out->nkeys = combo.nkeys;
        std::memcpy(out->keys, combo.keys, sizeof(out->keys));
        return true;
    }

    if (!std::strcmp(type, "text")) {
        char text[limits::kMaxTextLen + 1];
        std::snprintf(sub, sizeof(sub), "%s.text", path);
        if (context.view->find(token, "text") < 0) return fail(context, sub, "missing field");
        if (!get_str(context, token, "text", path, text, sizeof(text), true)) return false;
        if (text[0] == '\0') return fail(context, sub, "empty text");
        uint16_t     off         = 0;
        const size_t text_length = std::strlen(text);
        if (!pool_add(context.profile, text, text_length, &off)) return fail(context, sub, "profile text pool full");
        out->type = ActionType::Text;
        out->off  = off;
        out->len  = static_cast<uint16_t>(text_length);
        return true;
    }

    if (!std::strcmp(type, "seq")) {
        if (in_seq) return fail(context, sub, "seq cannot be nested");
        return parse_seq(context, token, path, out);
    }

    if (!std::strcmp(type, "delay")) {
        if (!in_seq) return fail(context, sub, "delay only allowed inside seq");
        int32_t   delay_ms    = 0;
        const int delay_token = context.view->find(token, "ms");
        std::snprintf(sub, sizeof(sub), "%s.ms", path);
        if (delay_token < 0 || !context.view->get_int(delay_token, &delay_ms) || delay_ms < 0 || delay_ms > 5000)
            return fail(context, sub, "integer 0..5000");
        out->type   = ActionType::Delay;
        out->amount = static_cast<int16_t>(delay_ms);
        return true;
    }

    if (!std::strcmp(type, "media")) {
        char name[16];
        if (!get_str(context, token, "code", path, name, sizeof(name), true)) return false;
        uint16_t usage = 0;
        if (!hidkeys::lookup_media(name, std::strlen(name), &usage)) {
            std::snprintf(sub, sizeof(sub), "%s.code", path);
            return fail(context, sub, "unknown media code");
        }
        out->type = ActionType::Media;
        out->code = usage;
        return true;
    }

    if (!std::strcmp(type, "mouse")) {
        out->type = ActionType::Mouse;
        return parse_mouse(context, token, path, out);
    }

    if (!std::strcmp(type, "profile")) {
        char target[limits::kIdMax + 1];
        if (!get_str(context, token, "target", path, target, sizeof(target), true)) return false;
        out->type = ActionType::Profile;
        if (!std::strcmp(target, "next")) {
            out->sub = static_cast<uint8_t>(ProfileTarget::Next);
            return true;
        }
        if (!std::strcmp(target, "prev")) {
            out->sub = static_cast<uint8_t>(ProfileTarget::Prev);
            return true;
        }
        std::snprintf(sub, sizeof(sub), "%s.target", path);
        if (!is_valid_profile_id(target, std::strlen(target))) return fail(context, sub, "invalid profile id");
        uint16_t off = 0;
        if (!pool_add(context.profile, target, std::strlen(target), &off))
            return fail(context, sub, "profile text pool full");
        out->sub = static_cast<uint8_t>(ProfileTarget::ById);
        out->off = off;
        out->len = static_cast<uint16_t>(std::strlen(target));
        return true;
    }

    if (!std::strcmp(type, "timer")) return parse_timer(context, token, path, out);

    return fail(context, sub, "unknown action type");
}

/** Optional action field (tap/hold/fn/cw/...) of obj. */
// A missing tap/hold/fn/cw/ccw/click is simply 'no action' (ActionType::None).
bool parse_optional_action(Ctx& context, int obj, const char* key, const char* path, Action* out) {
    const int token = context.view->find(obj, key);
    if (token < 0) {
        *out = Action();
        return true;
    }
    char sub[96];
    std::snprintf(sub, sizeof(sub), "%s.%s", path, key);
    return parse_action(context, token, sub, out, false);
}

// "#RRGGBB" -> 0xRRGGBB. Optional; the default colour is kept when absent.
bool parse_color(Ctx& context, int root, const char* path, uint32_t* out, bool* present = nullptr) {
    const int token = context.view->find(root, "color");
    if (present) *present = token >= 0;
    if (token < 0) return true;  // keep default
    char hex_text[12];
    if (!context.view->is_string(token) || context.view->copy_string(token, hex_text, sizeof(hex_text)) != 7 ||
        hex_text[0] != '#')
        return fail(context, path, "expected #RRGGBB");
    uint32_t value = 0;
    for (int digit_index = 1; digit_index < 7; ++digit_index) {
        const char digit_char = hex_text[digit_index];
        int        digit_value;
        if (digit_char >= '0' && digit_char <= '9')
            digit_value = digit_char - '0';
        else if (digit_char >= 'a' && digit_char <= 'f')
            digit_value = digit_char - 'a' + 10;
        else if (digit_char >= 'A' && digit_char <= 'F')
            digit_value = digit_char - 'A' + 10;
        else
            return fail(context, path, "expected #RRGGBB");
        value = (value << 4) | static_cast<uint32_t>(digit_value);
    }
    *out = value;
    return true;
}

}  // namespace

// Profile ids end up in file names (/profiles/<id>.json), hence the strict character set.
bool is_valid_profile_id(const char* id, size_t len) {
    if (len < 1 || len > limits::kIdMax) return false;
    for (size_t char_index = 0; char_index < len; ++char_index) {
        const char character = id[char_index];
        const bool ok        = (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') ||
                               character == '-' || character == '_';
        if (!ok) return false;
    }
    return true;
}

int icon_from_name(const char* name, size_t len) {
    for (uint8_t icon_index = 0; icon_index < kIconCount; ++icon_index) {
        if (std::strlen(kIconNames[icon_index]) == len && std::memcmp(kIconNames[icon_index], name, len) == 0)
            return icon_index;
    }
    return -1;
}

// "combos": [{"keys":[1,2],"action":{...}}, ...] - key numbers are 1-based like the K1..K9 labels. At most
// limits::kMaxCombos; two different keys each; a pair may appear only once (in either order).
static bool parse_combos(Ctx& context, int array_token, Profile* out) {
    if (array_token < 0) return true;
    if (!context.view->is_array(array_token)) return fail(context, "combos", "must be an array");
    const int combo_count = context.view->at(array_token).size;
    if (combo_count > static_cast<int>(limits::kMaxCombos)) return fail(context, "combos", "too many combos (max 6)");
    int cursor = array_token + 1;
    for (int combo_index = 0; combo_index < combo_count; ++combo_index) {
        char path[32];
        std::snprintf(path, sizeof(path), "combos[%d]", combo_index);
        if (!context.view->is_object(cursor)) return fail(context, path, "must be an object");
        char sub[48];
        std::snprintf(sub, sizeof(sub), "%s.keys", path);
        const int keys_token = context.view->find(cursor, "keys");
        if (keys_token < 0 || !context.view->is_array(keys_token) || context.view->at(keys_token).size != 2)
            return fail(context, sub, "two key numbers 1..9");
        int32_t first = 0, second = 0;
        if (!context.view->get_int(keys_token + 1, &first) || !context.view->get_int(keys_token + 2, &second) ||
            first < 1 || first > cfg::kKeyCount || second < 1 || second > cfg::kKeyCount)
            return fail(context, sub, "two key numbers 1..9");
        if (first == second) return fail(context, sub, "two different keys");
        for (int earlier = 0; earlier < combo_index; ++earlier) {
            const Combo& other = out->combos[earlier];
            if ((other.key_a == first - 1 && other.key_b == second - 1) ||
                (other.key_a == second - 1 && other.key_b == first - 1))
                return fail(context, sub, "this pair is already used");
        }
        std::snprintf(sub, sizeof(sub), "%s.action", path);
        const int action_token = context.view->find(cursor, "action");
        if (action_token < 0) return fail(context, sub, "missing field");
        Combo& combo = out->combos[combo_index];
        combo.key_a  = static_cast<uint8_t>(first - 1);
        combo.key_b  = static_cast<uint8_t>(second - 1);
        if (!parse_action(context, action_token, sub, &combo.action, false)) return false;
        out->ncombos = static_cast<uint8_t>(combo_index + 1);
        cursor       = context.view->skip(cursor);
    }
    return true;
}

// Validate a whole profile and convert it into the fixed-size Profile struct (no heap). This is the
// single gatekeeper: the same rules as schema/profile.schema.json, which the web app uses. A change
// to one of them must change the other (and the profiles in profiles/ and the tests).
// Order: size check, JSON syntax, id/name/icon/colour, the 9 keys, the optional encoder.
bool parse_profile(const char* json, size_t len, Profile* out, ParseError* err) {
    Ctx context{nullptr, out, err};
    // Reject oversized input before touching the tokenizer.
    if (len > limits::kMaxProfileBytes) return fail(context, "", "profile larger than 4 KB");

    *out = Profile();
    jsmn_parser parser;
    jsmn_init(&parser);
    const int token_count = jsmn_parse(&parser, json, len, g_tokens, kMaxTokens);
    if (token_count < 1 || g_tokens[0].type != JSMN_OBJECT) {
        return fail(context, "", token_count == JSMN_ERROR_NOMEM ? "profile too complex" : "invalid JSON");
    }
    JsonView view(json, g_tokens, token_count);
    context.view = &view;

    char id[limits::kIdMax + 2];
    if (!get_str(context, 0, "id", "", id, sizeof(id), true)) return false;
    if (!is_valid_profile_id(id, std::strlen(id))) return fail(context, "id", "1..23 chars of a-z 0-9 - _");
    std::strcpy(out->id, id);

    if (!get_str(context, 0, "name", "", out->name, sizeof(out->name), true)) return false;
    if (out->name[0] == '\0') return fail(context, "name", "empty name");

    if (!parse_icon_ref(context, 0, "", &out->icon, out->icon_id)) return false;
    if (!parse_color(context, 0, "color", &out->color)) return false;
    {  // "trigger": "press" (default) or "release"
        char trigger[12];
        if (!get_str(context, 0, "trigger", "", trigger, sizeof(trigger), false)) return false;
        if (trigger[0] != '\0' && std::strcmp(trigger, "press") != 0 && std::strcmp(trigger, "release") != 0)
            return fail(context, "trigger", "press or release");
        out->trigger_release = std::strcmp(trigger, "release") == 0;
    }

    const int keys = view.find(0, "keys");
    if (keys < 0 || !view.is_array(keys) || view.at(keys).size != cfg::kKeyCount)
        return fail(context, "keys", "must be an array of 9 keys");
    int token_cursor = keys + 1;
    for (int key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
        char path[32];
        std::snprintf(path, sizeof(path), "keys[%d]", key_index);
        if (!view.is_object(token_cursor)) return fail(context, path, "must be an object");
        KeyBinding& key_binding = out->keys[key_index];
        if (!get_str(context, token_cursor, "label", path, key_binding.label, sizeof(key_binding.label), true))
            return false;
        if (!parse_optional_action(context, token_cursor, "tap", path, &key_binding.tap)) return false;
        if (!parse_optional_action(context, token_cursor, "hold", path, &key_binding.hold)) return false;
        if (!parse_optional_action(context, token_cursor, "fn", path, &key_binding.fn)) return false;
        if (!parse_optional_action(context, token_cursor, "tap2", path, &key_binding.tap2)) return false;
        if (!parse_optional_action(context, token_cursor, "tap3", path, &key_binding.tap3)) return false;
        if (!get_str(context, token_cursor, "hold_label", path, key_binding.hold_label, sizeof(key_binding.hold_label),
                     false) ||
            !get_str(context, token_cursor, "tap2_label", path, key_binding.tap2_label, sizeof(key_binding.tap2_label),
                     false) ||
            !get_str(context, token_cursor, "tap3_label", path, key_binding.tap3_label, sizeof(key_binding.tap3_label),
                     false) ||
            !get_str(context, token_cursor, "fn_label", path, key_binding.fn_label, sizeof(key_binding.fn_label),
                     false))
            return false;
        if (!parse_icon_ref(context, token_cursor, path, &key_binding.icon, key_binding.icon_id)) return false;
        {
            char color_path[40];
            std::snprintf(color_path, sizeof(color_path), "%s.color", path);
            if (!parse_color(context, token_cursor, color_path, &key_binding.color, &key_binding.has_color))
                return false;
        }
        token_cursor = view.skip(token_cursor);
    }

    const int enc = view.find(0, "encoder");
    if (enc >= 0) {
        if (!view.is_object(enc)) return fail(context, "encoder", "must be an object");
        if (!get_str(context, enc, "label", "encoder", out->encoder.label, sizeof(out->encoder.label), false))
            return false;
        if (!parse_optional_action(context, enc, "cw", "encoder", &out->encoder.cw)) return false;
        if (!parse_optional_action(context, enc, "ccw", "encoder", &out->encoder.ccw)) return false;
        if (!parse_optional_action(context, enc, "click", "encoder", &out->encoder.click)) return false;
    }
    return parse_combos(context, view.find(0, "combos"), out);
}
