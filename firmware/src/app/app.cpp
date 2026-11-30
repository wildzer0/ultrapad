/**
 * @file app.cpp
 * @brief See app.h.
 */
#include "app/app.h"

#include <cstdio>
#include <cstring>

#include "actions/describe.h"
#include "version.h"

namespace {

// Scratch profile: a profile is parsed here first and copied over active_ only if it is valid, so a corrupt file never destroys the one in use. (A Profile is ~4 KB: kept static, off the stack.)
Profile g_loaded;  // scratch for loading a profile without destroying the active one

bool reached(uint32_t now, uint32_t deadline_ms) {
    return static_cast<int32_t>(now - deadline_ms) >= 0;
}

// Allowed values (seconds, 0 = never) for the Dim / Off rows of the settings screen; editing steps through them.
const uint16_t kDimSteps[] = {0, 10, 30, 60, 120, 300};
const uint16_t kOffSteps[] = {0, 60, 120, 300, 600, 1800};

template <size_t N>
// Index of the step closest to an arbitrary stored value (settings.json may hold any number).
size_t nearest_step(const uint16_t (&steps)[N], uint16_t value) {
    size_t best = 0;
    for (size_t step_index = 1; step_index < N; ++step_index) {
        const int candidate_distance = static_cast<int>(steps[step_index]) - value,
                  best_distance      = static_cast<int>(steps[best]) - value;
        if ((candidate_distance < 0 ? -candidate_distance : candidate_distance) <
            (best_distance < 0 ? -best_distance : best_distance))
            best = step_index;
    }
    return best;
}

template <size_t N> uint16_t step_value(const uint16_t (&steps)[N], uint16_t current, int8_t dir) {
    const int target_index = static_cast<int>(nearest_step(steps, current)) + dir;
    return steps[target_index < 0 ? 0 : (target_index >= static_cast<int>(N) ? N - 1 : target_index)];
}

void copy_str(char* dst, size_t cap, const char* src) {
    std::snprintf(dst, cap, "%s", src);
}

/** Short label for the Fn layer of the map. */
void fn_label(const Action& action, const Profile& profile, char* out, size_t cap) {
    if (action.type == ActionType::None) {
        copy_str(out, cap, "-");
        return;
    }
    if (action.type == ActionType::Profile) {
        copy_str(out, cap, action.sub == static_cast<uint8_t>(ProfileTarget::Prev) ? "Prev prof" : "Next prof");
        return;
    }
    char description[48];
    describe_action(action, profile, description, sizeof(description));
    copy_str(out, cap, description);  // truncated by snprintf to the label size
}

}  // namespace

// App owns everything that happens on core 0 after the raw inputs: gestures, the executor, profiles,
// settings and the protocol handler. The members are wired together here (ExecHost = this).
App::App(Storage& storage, HidSink& hid)
    : fs_(storage), store_(fs_, settings_), exec_(hid, *this), protocol_(store_, settings_, fs_, *this) {}

// ------------------------------------------------------------------------------------------
// Boot
// ------------------------------------------------------------------------------------------

// Boot: load settings, scan the stored profiles, activate the one saved as active (falling back to
// the first loadable one if it is corrupt), then publish the first UI snapshot.
void App::init(uint32_t now_ms) {
    settings_load(fs_, &settings_);
    store_.begin();
    int profile_position = store_.index_of(settings_.active, std::strlen(settings_.active));
    if (profile_position < 0) profile_position = 0;
    if (!activate_index(static_cast<uint8_t>(profile_position))) {
        // Corrupt active profile: try the others before giving up.
        for (uint8_t profile_index = 0; profile_index < store_.count(); ++profile_index) {
            if (activate_index(profile_index)) break;
        }
    }
    last_input_ms_ = now_ms;
    apply_settings();
    snap_.toast[0] = '\0';
    publish();
}

// ------------------------------------------------------------------------------------------
// Inputs
// ------------------------------------------------------------------------------------------

// The three on_* inputs do the same four things: note the activity time (power saving), queue an
// event for the web app (only if one is connected), feed the gesture engine, then pump() the
// resulting gestures and publish a fresh snapshot for core 1.
void App::on_key(uint8_t index, bool down, uint32_t now_ms) {
    last_input_ms_ = now_ms;
    HostEvent host_event;
    host_event.kind  = HostEvent::Kind::Key;
    host_event.index = index;
    host_event.down  = down;
    push_event(host_event);
    gestures_.key_event(index, down, now_ms);
    pump(now_ms);
    update_power(now_ms);
    publish();
}

void App::on_encoder_rotate(int8_t dir, uint32_t now_ms) {
    last_input_ms_ = now_ms;
    HostEvent host_event;
    host_event.kind = HostEvent::Kind::Encoder;
    host_event.dir  = dir;
    push_event(host_event);
    gestures_.encoder_rotate(dir, now_ms);
    pump(now_ms);
    update_power(now_ms);
    publish();
}

void App::on_encoder_button(bool down, uint32_t now_ms) {
    last_input_ms_ = now_ms;
    enc_down_      = down;
    HostEvent host_event;
    host_event.kind = HostEvent::Kind::EncoderButton;
    host_event.down = down;
    push_event(host_event);
    gestures_.encoder_button(down, now_ms);
    pump(now_ms);
    update_power(now_ms);
    publish();
}

// Called every main-loop iteration (about 1 ms): timers of the executor and the gesture engine, deferred profile switches, power state, delayed settings save.
void App::tick(uint32_t now_ms) {
    exec_.tick(now_ms);
    gestures_.tick(now_ms);
    pump(now_ms);
    apply_pending_switch();
    update_power(now_ms);

    // Save settings 2 s after the last change, never while typing a macro.
    // Settings are written 2 s after the last change (not on every step of the on-screen editor) and never while a macro is typing, because a flash write pauses the other core.
    if (settings_.dirty && !exec_.busy()) {
        if (settings_dirty_since_ == 0) settings_dirty_since_ = now_ms | 1u;
        if (reached(now_ms, settings_dirty_since_ + 2000u)) {
            settings_save(fs_, &settings_);
            settings_dirty_since_ = 0;
        }
    }
    publish();
}

// Called by the CDC layer when the web app opens/closes the port (DTR). Events are only queued while connected.
void App::set_host_connected(bool connected) {
    connected_      = connected;
    snap_.connected = connected;
    publish();
}

// Small ring buffer (16) of events for the web app: when full the newest is dropped, never the input path blocked.
bool App::pop_event(HostEvent* out) {
    if (ev_tail_ == ev_head_) return false;
    *out     = events_[ev_tail_];
    ev_tail_ = static_cast<uint8_t>((ev_tail_ + 1) % 16);
    return true;
}

void App::push_event(const HostEvent& host_event) {
    if (!connected_) return;  // nobody is listening
    const uint8_t next = static_cast<uint8_t>((ev_head_ + 1) % 16);
    if (next == ev_tail_) return;  // full: drop the newest
    events_[ev_head_] = host_event;
    ev_head_          = next;
}

// ------------------------------------------------------------------------------------------
// Gesture dispatch
// ------------------------------------------------------------------------------------------

// Drain the gesture queue into dispatch(), then apply a profile switch if one was requested.
void App::pump(uint32_t now_ms) {
    GestureEvent gesture;
    while (gestures_.pop(&gesture))
        dispatch(gesture, now_ms);
    apply_pending_switch();
}

const Action& App::key_action(uint8_t key, KeySlot slot) const {
    const KeyBinding& key_binding = active_.keys[key];
    return slot == KeySlot::Tap ? key_binding.tap : slot == KeySlot::Hold ? key_binding.hold : key_binding.fn;
}

const Action& App::enc_action(EncSlot slot) const {
    return slot == EncSlot::Cw    ? active_.encoder.cw
           : slot == EncSlot::Ccw ? active_.encoder.ccw
                                  : active_.encoder.click;
}

// Route a gesture according to the current screen. THE place to change what a gesture does.
// With cfg::kEncoderButtonSelectsProfile the Home screen turns the encoder click / long press into
// next / previous profile and ignores the selector and the menu (see dispatch_home).
void App::dispatch(const GestureEvent& gesture, uint32_t now_ms) {
    // A key release always reaches the executor, whatever the screen: nothing may stay stuck.
    if (gesture.type == GestureEvent::Type::KeyRelease) exec_.release(gesture.index);

    switch (snap_.screen) {
        case Screen::Home: dispatch_home(gesture, now_ms); break;
        case Screen::Selector:
            if (gesture.type == GestureEvent::Type::SelectorStep && snap_.sel_count > 0) {
                const int profile_count = snap_.sel_count;
                snap_.sel_index         = static_cast<uint8_t>(
                    ((snap_.sel_index + gesture.dir) % profile_count + profile_count) % profile_count);
                copy_str(snap_.sel_name, sizeof(snap_.sel_name), store_.meta(snap_.sel_index).name);
            } else if (gesture.type == GestureEvent::Type::SelectorConfirm) {
                if (snap_.sel_index != active_index_) activate_index(snap_.sel_index);
                go(Screen::Home);
            }
            break;
        case Screen::Menu: dispatch_menu(gesture); break;
        case Screen::Settings: dispatch_settings(gesture); break;
        case Screen::Test: dispatch_test(gesture); break;
        case Screen::Map: dispatch_map(gesture); break;
    }
}

void App::step_profile(int dir) {
    const int profile_count = store_.count();
    if (profile_count < 2) return;
    activate_index(static_cast<uint8_t>(((active_index_ + dir) % profile_count + profile_count) % profile_count));
}

void App::dispatch_home(const GestureEvent& gesture, uint32_t now_ms) {
    switch (gesture.type) {
        case GestureEvent::Type::KeyPress: {
            const Action& action = key_action(gesture.index, gesture.slot);
            if (action.type == ActionType::None) break;
            if (active_.keys[gesture.index].label[0]) show_toast(active_.keys[gesture.index].label);
            if (!remote_test_) exec_.press(gesture.index, action, now_ms);
            break;
        }
        case GestureEvent::Type::EncoderTrigger: {
            if (enc_button_profiles_ && gesture.enc == EncSlot::Click) {  // button = next profile
                step_profile(+1);
                break;
            }
            const Action& action = enc_action(gesture.enc);
            if (action.type == ActionType::None) break;
            if (active_.encoder.label[0] && gesture.enc == EncSlot::Click) show_toast(active_.encoder.label);
            if (!remote_test_) exec_.pulse(Executor::kEncoderSource, action, now_ms);
            break;
        }
        case GestureEvent::Type::MenuOpen:
            if (enc_button_profiles_) {  // long press = previous profile
                step_profile(-1);
                break;
            }
            if (!display_present_) break;  // nobody could see the menu
            snap_.menu_index = 0;
            go(Screen::Menu);
            break;
        case GestureEvent::Type::SelectorOpen:
            if (enc_button_profiles_) break;  // press+rotate does nothing in this mode
            snap_.sel_count = store_.count();
            snap_.sel_index = static_cast<uint8_t>(active_index_);
            for (uint8_t profile_index = 0; profile_index < store_.count(); ++profile_index) {
                snap_.sel_icons[profile_index]  = store_.meta(profile_index).icon;
                snap_.sel_colors[profile_index] = store_.meta(profile_index).color;
            }
            copy_str(snap_.sel_name, sizeof(snap_.sel_name), store_.meta(snap_.sel_index).name);
            go(Screen::Selector);
            break;
        default: break;
    }
}

void App::dispatch_menu(const GestureEvent& gesture) {
    if (gesture.type == GestureEvent::Type::MenuOpen) {
        go(Screen::Home);
        return;
    }
    if (gesture.type != GestureEvent::Type::EncoderTrigger) return;
    if (gesture.enc == EncSlot::Cw)
        snap_.menu_index = static_cast<uint8_t>((snap_.menu_index + 1) % kMenuItems);
    else if (gesture.enc == EncSlot::Ccw)
        snap_.menu_index = static_cast<uint8_t>((snap_.menu_index + kMenuItems - 1) % kMenuItems);
    else {
        switch (snap_.menu_index) {
            case 0: go(Screen::Map); break;
            case 1:
                snap_.test_line1[0] = snap_.test_line2[0] = '\0';
                go(Screen::Test);
                break;
            case 2:
                snap_.settings_row     = 0;
                snap_.settings_editing = false;
                confirm_update_        = false;
                go(Screen::Settings);
                break;
            default: go(Screen::Home); break;
        }
    }
}

// Settings screen: rotate = move/change, click = start/stop editing a row, long press = back to the menu.
// The "Update FW" row needs two clicks in a row to ask for the bootloader.
void App::dispatch_settings(const GestureEvent& gesture) {
    if (gesture.type == GestureEvent::Type::MenuOpen) {
        snap_.settings_editing = false;
        confirm_update_        = false;
        go(Screen::Menu);
        return;
    }
    if (gesture.type != GestureEvent::Type::EncoderTrigger) return;
    const int8_t dir = gesture.enc == EncSlot::Cw ? 1 : -1;
    if (gesture.enc != EncSlot::Click) {
        confirm_update_ = false;
        if (snap_.settings_editing) {
            settings_edit(snap_.settings_row, dir);
        } else {
            const uint8_t row_count = settings_row_count();
            snap_.settings_row      = static_cast<uint8_t>((snap_.settings_row + row_count + dir) % row_count);
        }
        return;
    }
    const SettingsItem item = settings_item(snap_.settings_row);
    if (item == SettingsItem::UpdateFirmware) {  // Update firmware: ask twice
        if (confirm_update_) bootloader_requested_ = true;
        confirm_update_ = !confirm_update_;
    } else if (item != SettingsItem::Info) {
        snap_.settings_editing = !snap_.settings_editing;
    }
}

// Test screen: shows what a key/knob WOULD do (nothing is sent to the PC), for checking a profile.
void App::dispatch_test(const GestureEvent& gesture) {
    char desc[40];
    switch (gesture.type) {
        case GestureEvent::Type::KeyPress: {
            const Action& action = key_action(gesture.index, gesture.slot);
            const char*   slot   = gesture.slot == KeySlot::Tap ? "" : gesture.slot == KeySlot::Hold ? " hold" : " fn";
            std::snprintf(snap_.test_line1, sizeof(snap_.test_line1), "K%u%s %s", gesture.index + 1u, slot,
                          active_.keys[gesture.index].label);
            describe_action(action, active_, desc, sizeof(desc));
            copy_str(snap_.test_line2, sizeof(snap_.test_line2), desc);
            break;
        }
        case GestureEvent::Type::EncoderTrigger: {
            const Action& action    = enc_action(gesture.enc);
            const char*   slot_name = gesture.enc == EncSlot::Cw ? "cw" : gesture.enc == EncSlot::Ccw ? "ccw" : "click";
            std::snprintf(snap_.test_line1, sizeof(snap_.test_line1), "ENC %s %s", slot_name, active_.encoder.label);
            describe_action(action, active_, desc, sizeof(desc));
            copy_str(snap_.test_line2, sizeof(snap_.test_line2), desc);
            break;
        }
        case GestureEvent::Type::MenuOpen: go(Screen::Menu); break;
        default: break;
    }
}

// Map screen: the 9 labels, switching to the Fn labels while the encoder is held.
void App::dispatch_map(const GestureEvent& gesture) {
    // Holding the encoder shows the Fn layer, so a long press must not exit; a click does.
    if (gesture.type == GestureEvent::Type::EncoderTrigger && gesture.enc == EncSlot::Click) go(Screen::Menu);
}

// ------------------------------------------------------------------------------------------
// Profiles and settings
// ------------------------------------------------------------------------------------------

// Make profile #index the active one: parse it, tell the gesture engine which keys have a `hold`
// action, remember it in settings, give the executor its context, tell the web app, show a toast.
bool App::activate_index(uint8_t index) {
    if (index >= store_.count() || !store_.load(index, &g_loaded)) {
        show_toast("Load error");
        return false;
    }
    active_       = g_loaded;
    active_index_ = index;
    for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
        gestures_.set_key_has_hold(key_index, active_.keys[key_index].hold.type != ActionType::None);
    }
    if (std::strcmp(settings_.active, active_.id) != 0) {
        copy_str(settings_.active, sizeof(settings_.active), active_.id);
        settings_.dirty = true;
    }
    exec_.set_context(&active_, settings_.os, settings_.layout);
    GestureEngine::Timing timing;
    timing.long_press_ms = settings_.long_press_ms;
    timing.key_hold_ms   = settings_.key_hold_ms;
    gestures_.set_timing(timing);

    HostEvent host_event;
    host_event.kind = HostEvent::Kind::ProfileChanged;
    copy_str(host_event.id, sizeof(host_event.id), active_.id);
    push_event(host_event);
    show_toast(active_.name);
    return true;
}

// Called by the executor for a `profile` action: only records the request (see apply_pending_switch).
void App::switch_profile(ProfileTarget target, const char* id, size_t len) {
    pending_switch_ = true;
    pending_target_ = target;
    if (target == ProfileTarget::ById && id) {
        std::snprintf(pending_id_, sizeof(pending_id_), "%.*s", static_cast<int>(len), id);
    }
}

// Apply a requested switch / reload, but only while no macro is running: a macro reads texts and
// steps straight out of the active profile, which a switch would replace.
void App::apply_pending_switch() {
    if (exec_.busy()) return;  // a macro is reading the active profile
    if (pending_reload_) {
        pending_reload_            = false;
        const int profile_position = store_.index_of(active_.id, std::strlen(active_.id));
        if (profile_position < 0 || !activate_index(static_cast<uint8_t>(profile_position))) activate_index(0);
    }
    if (!pending_switch_) return;
    pending_switch_         = false;
    const int profile_count = store_.count();
    if (profile_count == 0) return;
    int profile_position = active_index_;
    if (pending_target_ == ProfileTarget::Next)
        profile_position = (profile_position + 1) % profile_count;
    else if (pending_target_ == ProfileTarget::Prev)
        profile_position = (profile_position + profile_count - 1) % profile_count;
    else
        profile_position = store_.index_of(pending_id_, std::strlen(pending_id_));
    if (profile_position >= 0 && profile_position != active_index_)
        activate_index(static_cast<uint8_t>(profile_position));
}

// Same, requested by the web app (`activate`): checked first so the reply can be an error.
bool App::activate_profile(const char* id, size_t len) {
    const int profile_position = store_.index_of(id, len);
    if (profile_position < 0) return false;
    pending_switch_ = true;
    pending_target_ = ProfileTarget::ById;
    std::snprintf(pending_id_, sizeof(pending_id_), "%.*s", static_cast<int>(len), id);
    apply_pending_switch();
    return true;
}

// The web app added/changed/deleted/reordered profiles: reload the active one in case it was replaced or removed.
void App::profiles_changed() {
    pending_reload_ = true;  // the active profile may have been replaced or deleted
    apply_pending_switch();
    publish();
}

// Test mode of the web app: inputs are reported as events but NOT executed; all keys are released when it starts.
void App::set_remote_test(bool enabled) {
    remote_test_ = enabled;
    if (enabled) exec_.release_all();
    snap_.remote_test = enabled;
    publish();
}

void App::settings_changed() {
    apply_settings();
    publish();
}

// Push the settings that other parts need (executor OS/layout, display values via the snapshot).
void App::apply_settings() {
    exec_.set_context(&active_, settings_.os, settings_.layout);
    GestureEngine::Timing timing;
    timing.long_press_ms = settings_.long_press_ms;
    timing.key_hold_ms   = settings_.key_hold_ms;
    gestures_.set_timing(timing);
    snap_.brightness = settings_.brightness;
    snap_.rotation   = settings_.rotation;
    snap_.home_style = settings_.home_style;
}

// Rows of the on-device settings screen, top to bottom. Brightness and Dim only exist when the display module has a
// backlight pin (cfg::kLcdHasBacklightPin): without one they would do nothing.
App::SettingsItem App::settings_item(uint8_t row) const {
    static constexpr SettingsItem kAllItems[] = {
        SettingsItem::Os,  SettingsItem::Layout,   SettingsItem::Brightness, SettingsItem::Dim,
        SettingsItem::Off, SettingsItem::Rotation, SettingsItem::Home,       SettingsItem::UpdateFirmware,
        SettingsItem::Info};
    uint8_t shown = 0;
    for (const SettingsItem item : kAllItems) {
        if (!cfg::kLcdHasBacklightPin && (item == SettingsItem::Brightness || item == SettingsItem::Dim)) continue;
        if (shown++ == row) return item;
    }
    return SettingsItem::Info;
}

uint8_t App::settings_row_count() const {
    return static_cast<uint8_t>(cfg::kLcdHasBacklightPin ? kSettingsRows : kSettingsRows - 2);
}

// Text of each row of the on-device settings screen.
void App::settings_row_text(uint8_t row, char* out, size_t cap) const {
    const Settings& settings = settings_;
    switch (settings_item(row)) {
        case SettingsItem::Os:
            std::snprintf(out, cap, "OS  %s",
                          settings.os == hidkeys::HostOs::Mac     ? "mac"
                          : settings.os == hidkeys::HostOs::Linux ? "linux"
                                                                  : "win");
            break;
        case SettingsItem::Layout:
            std::snprintf(out, cap, "Layout  %s",
                          settings.layout == Layout::ItWin   ? "it-win"
                          : settings.layout == Layout::ItMac ? "it-mac"
                                                             : "us");
            break;
        case SettingsItem::Brightness: std::snprintf(out, cap, "Bright  %u%%", settings.brightness); break;
        case SettingsItem::Dim:
            if (settings.dim_s)
                std::snprintf(out, cap, "Dim  %us", settings.dim_s);
            else
                std::snprintf(out, cap, "Dim  never");
            break;
        case SettingsItem::Off:
            if (settings.off_s)
                std::snprintf(out, cap, "Off  %us", settings.off_s);
            else
                std::snprintf(out, cap, "Off  never");
            break;
        case SettingsItem::Rotation: std::snprintf(out, cap, "Rotate  %u", settings.rotation); break;
        case SettingsItem::Home:
            std::snprintf(out, cap, "Home  %s",
                          settings.home_style == 1   ? "name"
                          : settings.home_style == 2 ? "big"
                                                     : "icon");
            break;
        case SettingsItem::UpdateFirmware:
            std::snprintf(out, cap, "%s", confirm_update_ ? "Sure? click" : "Update FW");
            break;
        case SettingsItem::Info: std::snprintf(out, cap, "FW %s p%d", kFwVersion, kProto); break;
    }
}

// Change one setting by one step (enum values wrap around, numbers are clamped).
void App::settings_edit(uint8_t row, int8_t dir) {
    Settings& settings = settings_;
    switch (settings_item(row)) {
        case SettingsItem::Os:
            settings.os = static_cast<hidkeys::HostOs>((static_cast<int>(settings.os) + 3 + dir) % 3);
            break;
        case SettingsItem::Layout:
            settings.layout = static_cast<Layout>((static_cast<int>(settings.layout) + 3 + dir) % 3);
            break;
        case SettingsItem::Brightness: {
            int brightness      = settings.brightness + dir * 5;
            settings.brightness = static_cast<uint8_t>(brightness < 5 ? 5 : brightness > 100 ? 100 : brightness);
            break;
        }
        case SettingsItem::Dim: settings.dim_s = step_value(kDimSteps, settings.dim_s, dir); break;
        case SettingsItem::Off: settings.off_s = step_value(kOffSteps, settings.off_s, dir); break;
        case SettingsItem::Rotation: settings.rotation = settings.rotation == 0 ? 180 : 0; break;
        case SettingsItem::Home: settings.home_style = static_cast<uint8_t>((settings.home_style + 3 + dir) % 3); break;
        default: return;  // Update FW and the info row are not editable
    }
    settings.dirty = true;
    apply_settings();
}

// ------------------------------------------------------------------------------------------
// Power, toast, snapshot
// ------------------------------------------------------------------------------------------

// Display power state from idle time and USB suspend: Active -> Dim -> Off.
void App::update_power(uint32_t now_ms) {
    const uint32_t idle  = now_ms - last_input_ms_;
    Power          power = Power::Active;
    if (usb_suspended_)
        power = Power::Off;
    else if (settings_.off_s && idle >= settings_.off_s * 1000u)
        power = Power::Off;
    else if (settings_.dim_s && idle >= settings_.dim_s * 1000u)
        power = Power::Dim;
    snap_.power = power;
}

// A toast is shown when toast_seq changes, so the same text twice in a row still re-appears.
void App::show_toast(const char* text) {
    copy_str(snap_.toast, sizeof(snap_.toast), text);
    ++snap_.toast_seq;
}

void App::go(Screen screen) {
    snap_.screen = screen;
}

// Copy what the UI shows into the snapshot. The map/settings texts are only built while those screens are open.
void App::refresh_snapshot() {
    snap_.connected   = connected_;
    snap_.remote_test = remote_test_;
    copy_str(snap_.name, sizeof(snap_.name), active_.name);
    snap_.icon  = active_.icon;
    snap_.color = active_.color;
    copy_str(snap_.enc_label, sizeof(snap_.enc_label), active_.encoder.label);
    if (snap_.screen == Screen::Map) {
        snap_.map_fn_layer = enc_down_;
        for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
            copy_str(snap_.map_labels[key_index], sizeof(snap_.map_labels[key_index]), active_.keys[key_index].label);
            fn_label(active_.keys[key_index].fn, active_, snap_.map_fn_labels[key_index],
                     sizeof(snap_.map_fn_labels[key_index]));
        }
    }
    if (snap_.screen == Screen::Settings) {
        snap_.settings_count = settings_row_count();
        for (uint8_t row_index = 0; row_index < snap_.settings_count; ++row_index)
            settings_row_text(row_index, snap_.settings_text[row_index], sizeof(snap_.settings_text[row_index]));
    }
}

// Publish the snapshot to core 1 with a seqlock: seq is odd while writing, even when consistent.
// No locks, so core 0 never waits for the display core.
void App::publish() {
    refresh_snapshot();
    const uint32_t sequence = seq_.load(std::memory_order_relaxed);
    seq_.store(sequence + 1, std::memory_order_release);  // odd: writing
    std::atomic_thread_fence(std::memory_order_release);
    shadow_ = snap_;
    std::atomic_thread_fence(std::memory_order_release);
    seq_.store(sequence + 2, std::memory_order_release);  // even: consistent
}

// Core 1: copy the last consistent snapshot, retrying if core 0 was writing meanwhile.
void App::read_snapshot(UiSnapshot* out) const {
    for (;;) {
        const uint32_t sequence = seq_.load(std::memory_order_acquire);
        if (sequence & 1u) continue;
        *out = shadow_;
        std::atomic_thread_fence(std::memory_order_acquire);
        if (seq_.load(std::memory_order_relaxed) == sequence) return;
    }
}
