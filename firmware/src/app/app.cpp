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

// Allowed values (seconds, 0 = never) for the "Auto home" row.
const uint16_t kHomeTimeoutSteps[] = {0, 10, 20, 30, 60, 120};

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

static_assert(limits::kMaxCombos == GestureEngine::kMaxCombos, "profile and gesture engine must agree on combos");

// App owns everything that happens on core 0 after the raw inputs: gestures, the executor, profiles,
// settings and the protocol handler. The members are wired together here (ExecHost = this).
App::App(Storage& storage, HidSink& hid, icons::IconStore* icons)
    : fs_(storage), icons_(icons), store_(fs_, settings_), exec_(hid, *this),
      protocol_(store_, settings_, fs_, *this, icons) {}

// ------------------------------------------------------------------------------------------
// Boot
// ------------------------------------------------------------------------------------------

// Boot: load settings, scan the stored profiles, activate the one saved as active (falling back to
// the first loadable one if it is corrupt), then publish the first UI snapshot.
void App::init(uint32_t now_ms) {
    settings_load(fs_, &settings_);
    stats_load(fs_, &stats_);
    ++stats_.boots;
    stats_.dirty = true;
    boot_ms_ = stats_second_ms_ = stats_saved_ms_ = now_ms;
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
    booted_        = true;
    publish();
}

// ------------------------------------------------------------------------------------------
// Inputs
// ------------------------------------------------------------------------------------------

// The three on_* inputs do the same four things: note the activity time (power saving), queue an
// event for the web app (only if one is connected), feed the gesture engine, then pump() the
// resulting gestures and publish a fresh snapshot for core 1.
void App::on_key(uint8_t index, bool down, uint32_t now_ms) {
    last_input_ms_ = now_ms_ = now_ms;
    if (down) timer_.acknowledge();
    update_gesture_mode();
    HostEvent host_event;
    host_event.kind  = HostEvent::Kind::Key;
    host_event.index = index;
    host_event.down  = down;
    push_event(host_event);
    gestures_.key_event(index, down, now_ms);
    pump(now_ms);
    // Trigger-at-release: a key with a `hold` action sends no gesture until it is released or held long enough,
    // so show its tap right away; the real gesture replaces it (and a hold replaces it after the hold time).
    if (down && settings_.release_trigger && (snap_.screen == Screen::Home || snap_.screen == Screen::Timer) &&
        index < cfg::kKeyCount && !armed_[index].armed && !enc_down_ &&
        active_.keys[index].hold.type != ActionType::None && active_.keys[index].tap.type != ActionType::None) {
        arm_key(index, KeySlot::Tap);
    }
    update_power(now_ms);
    publish();
}

void App::on_encoder_rotate(int8_t dir, uint32_t now_ms) {
    last_input_ms_ = now_ms_ = now_ms;
    if (timer_.state() == Timer::State::Finished) timer_.acknowledge();
    update_gesture_mode();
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
    last_input_ms_ = now_ms_ = now_ms;
    if (down && timer_.acknowledge()) ack_click_ = true;
    if (down && exec_.looping()) exec_.stop_macro();  // panic button for a repeating macro: pressing the knob stops it
    update_gesture_mode();
    enc_down_ = down;
    if (down) enc_down_since_ms_ = now_ms;
    if (!down) map_fn_ = false;
    HostEvent host_event;
    host_event.kind = HostEvent::Kind::EncoderButton;
    host_event.down = down;
    push_event(host_event);
    gestures_.encoder_button(down, now_ms);
    pump(now_ms);
    if (!down) ack_click_ = false;
    update_power(now_ms);
    publish();
}

// Called every main-loop iteration (about 1 ms): timers of the executor and the gesture engine, deferred profile switches, power state, delayed settings save.
void App::tick(uint32_t now_ms) {
    now_ms_ = now_ms;
    exec_.tick(now_ms);
    update_gesture_mode();
    gestures_.tick(now_ms);
    pump(now_ms);
    apply_pending_switch();
    update_power(now_ms);
    update_home_timeout(now_ms);
    update_stats(now_ms);
    update_timer(now_ms);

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
    switch (slot) {
        case KeySlot::Tap: return key_binding.tap;
        case KeySlot::Hold: return key_binding.hold;
        case KeySlot::Tap2: return key_binding.tap2;
        case KeySlot::Tap3: return key_binding.tap3;
        default: return key_binding.fn;
    }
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
    if (gesture.type == GestureEvent::Type::KeyRelease) {
        if (gesture.index < cfg::kKeyCount && key_down_[gesture.index]) {  // lit until a moment after the release
            key_down_[gesture.index]      = false;
            key_lit_until_[gesture.index] = now_ms + cfg::kKeyLitMs;
        }
        exec_.release(gesture.index);
        finish_key(gesture.index, now_ms);  // trigger-at-release: fires the armed action, if any
    } else if (gesture.type == GestureEvent::Type::ComboRelease) {
        const uint8_t first_key = gestures_.combo_key(gesture.index);
        exec_.release(first_key);
        finish_key(first_key, now_ms);
    }

    switch (snap_.screen) {
        case Screen::Home: dispatch_home(gesture, now_ms); break;
        case Screen::Selector: dispatch_selector(gesture); break;
        case Screen::Menu: dispatch_menu(gesture); break;
        case Screen::Settings: dispatch_settings(gesture); break;
        case Screen::Test: dispatch_test(gesture); break;
        case Screen::Map: dispatch_map(gesture); break;
        case Screen::Stats: dispatch_stats(gesture); break;
        case Screen::Timer:
            // The keys keep working on the Timer page (it is where the pad rests while a timer runs); only the knob is the page's.
            if (gesture.type == GestureEvent::Type::KeyPress || gesture.type == GestureEvent::Type::ComboPress)
                dispatch_home(gesture, now_ms);
            else
                dispatch_timer(gesture);
            break;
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
            if (settings_.release_trigger) {  // only arm it: finish_key() runs it at release
                arm_key(gesture.index, gesture.slot);
                break;
            }
            light_key(gesture.index, now_ms);
            set_exec_note(gesture.slot, false, action, now_ms);
            count_key(gesture.index);
            if (active_.keys[gesture.index].label[0]) show_toast(active_.keys[gesture.index].label);
            if (remote_test_) break;
            // Double / triple taps are short pulses: a "while held" loop on them would end at once, so it runs once.
            if (gesture.slot == KeySlot::Tap2 || gesture.slot == KeySlot::Tap3)
                exec_.pulse(gesture.index, action, now_ms);
            else
                exec_.press(gesture.index, action, now_ms);
            break;
        }
        case GestureEvent::Type::ComboPress: {
            if (gesture.index >= active_.ncombos) break;
            const Combo& combo = active_.combos[gesture.index];
            // The two keys may have been previewed as ordinary presses while waiting for each other: forget that.
            armed_[combo.key_a] = ArmedKey();
            armed_[combo.key_b] = ArmedKey();
            if (combo.action.type == ActionType::None) {
                refresh_preview();
                break;
            }
            if (settings_.release_trigger) {
                arm_combo(gesture.index);
                break;
            }
            light_key(combo.key_a, now_ms);
            light_key(combo.key_b, now_ms);
            set_exec_note(KeySlot::Tap, true, combo.action, now_ms);
            count_key(combo.key_a);
            count_key(combo.key_b);
            if (!remote_test_) exec_.press(combo.key_a, combo.action, now_ms);
            break;
        }
        case GestureEvent::Type::EncoderTrigger: {
            if (gesture.enc != EncSlot::Click && any_armed()) {  // turning the knob cancels the held keys
                cancel_armed_keys();
                break;
            }
            if (gesture.enc == EncSlot::Click)
                ++stats_.knob_clicks;
            else
                ++stats_.knob_steps;
            stats_.dirty = true;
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
            fill_selector();
            go(Screen::Selector);
            snap_.sel_menu       = false;             // opened with the knob held: released = confirm
            snap_.sel_menu_entry = display_present_;  // after the last profile comes the menu
            break;
        default: break;
    }
}

// Fill the profile selector (ring of icons) from the profile list, starting on the active profile.
void App::fill_selector() {
    snap_.sel_count      = store_.count();
    snap_.sel_index      = static_cast<uint8_t>(active_index_);
    snap_.sel_menu_entry = false;
    for (uint8_t profile_index = 0; profile_index < store_.count(); ++profile_index) {
        snap_.sel_icons[profile_index] = store_.meta(profile_index).icon;
        copy_str(snap_.sel_icon_ids[profile_index], sizeof(snap_.sel_icon_ids[profile_index]),
                 store_.meta(profile_index).icon_id);
        snap_.sel_colors[profile_index] = store_.meta(profile_index).color;
    }
    copy_str(snap_.sel_name, sizeof(snap_.sel_name), store_.meta(snap_.sel_index).name);
}

void App::selector_step(int dir) {
    const int position_count = snap_.sel_count + (snap_.sel_menu_entry ? 1 : 0);
    if (position_count <= 0) return;
    snap_.sel_index =
        static_cast<uint8_t>(((snap_.sel_index + dir) % position_count + position_count) % position_count);
    if (selector_on_menu_entry())
        copy_str(snap_.sel_name, sizeof(snap_.sel_name), "Menu");
    else
        copy_str(snap_.sel_name, sizeof(snap_.sel_name), store_.meta(snap_.sel_index).name);
}

// The selector is on its last position, the one that opens the menu instead of choosing a profile.
bool App::selector_on_menu_entry() const {
    return snap_.sel_menu_entry && snap_.sel_index == snap_.sel_count;
}

// Confirm the selector: the chosen profile becomes active, or the menu opens.
void App::selector_confirm() {
    if (selector_on_menu_entry()) {
        snap_.menu_index = 0;
        go(Screen::Menu);
        return;
    }
    if (snap_.sel_index != active_index_) activate_index(snap_.sel_index);
    go(Screen::Home);
}

// Two ways in. Opened with the knob held (press + turn): steps and a release that confirms. Opened from the menu
// (Profiles): the knob only turns, a click confirms, a long press goes back to the menu.
void App::dispatch_selector(const GestureEvent& gesture) {
    if (snap_.sel_menu) {
        if (gesture.type == GestureEvent::Type::MenuOpen) {
            go(Screen::Menu);
        } else if (gesture.type == GestureEvent::Type::EncoderTrigger) {
            if (gesture.enc == EncSlot::Click) {
                if (snap_.sel_index != active_index_) activate_index(snap_.sel_index);
                go(Screen::Home);
            } else {
                selector_step(gesture.enc == EncSlot::Cw ? 1 : -1);
            }
        }
        return;
    }
    if (gesture.type == GestureEvent::Type::SelectorStep) {
        selector_step(gesture.dir);
    } else if (gesture.type == GestureEvent::Type::SelectorConfirm) {
        selector_confirm();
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
            case 0:  // the profile list: turn to choose, click to activate, long press to go back
                fill_selector();
                go(Screen::Selector);
                snap_.sel_menu = true;
                break;
            case 1: go(Screen::Map); break;
            case 2:
                snap_.test_line1[0] = snap_.test_line2[0] = '\0';
                go(Screen::Test);
                break;
            case 3: go(Screen::Timer); break;
            case 4:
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
    if (item == SettingsItem::Stats) {
        snap_.stats_page = 0;
        go(Screen::Stats);
    } else if (item == SettingsItem::UpdateFirmware) {  // Update firmware: ask twice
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
            const char*   slot   = gesture.slot == KeySlot::Tap    ? ""
                                   : gesture.slot == KeySlot::Hold ? " hold"
                                   : gesture.slot == KeySlot::Tap2 ? " x2"
                                   : gesture.slot == KeySlot::Tap3 ? " x3"
                                                                   : " fn";
            std::snprintf(snap_.test_line1, sizeof(snap_.test_line1), "K%u%s %s", gesture.index + 1u, slot,
                          active_.keys[gesture.index].label);
            describe_action(action, active_, desc, sizeof(desc));
            copy_str(snap_.test_line2, sizeof(snap_.test_line2), desc);
            break;
        }
        case GestureEvent::Type::ComboPress: {
            if (gesture.index >= active_.ncombos) break;
            const Combo& combo = active_.combos[gesture.index];
            std::snprintf(snap_.test_line1, sizeof(snap_.test_line1), "K%u+K%u combo", combo.key_a + 1u,
                          combo.key_b + 1u);
            describe_action(combo.action, active_, desc, sizeof(desc));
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

// Map screen: the 9 labels. A LONG press of the knob shows the Fn layer for as long as it stays down
// (map_fn_ is cleared when it is released); a quick click goes back to the menu.
void App::dispatch_map(const GestureEvent& gesture) {
    if (gesture.type == GestureEvent::Type::MenuOpen)
        map_fn_ = true;
    else if (gesture.type == GestureEvent::Type::EncoderTrigger && gesture.enc == EncSlot::Click)
        go(Screen::Menu);
}

// Statistics screen: turn = next / previous page, click or long press = back to the settings.
void App::dispatch_stats(const GestureEvent& gesture) {
    if (gesture.type == GestureEvent::Type::MenuOpen ||
        (gesture.type == GestureEvent::Type::EncoderTrigger && gesture.enc == EncSlot::Click)) {
        go(Screen::Settings);
    } else if (gesture.type == GestureEvent::Type::EncoderTrigger) {
        const int dir    = gesture.enc == EncSlot::Cw ? 1 : -1;
        snap_.stats_page = static_cast<uint8_t>((snap_.stats_page + kStatsPages + dir) % kStatsPages);
    }
}

// Timer screen: the knob picks a preset while idle (pomodoro, then countdowns); click starts / pauses; turning it
// while running goes to Home (the timer keeps going), while paused it cancels the timer; long press cancels a timer
// (idle: back to the menu).
void App::dispatch_timer(const GestureEvent& gesture) {
    if (gesture.type == GestureEvent::Type::MenuOpen) {
        if (timer_.active()) {  // long press with a timer: cancel it (a second one, idle, goes back to the menu)
            timer_.reset();
            show_toast("Timer off");
        } else {
            go(Screen::Menu);
        }
        return;
    }
    if (gesture.type != GestureEvent::Type::EncoderTrigger) return;
    if (gesture.enc == EncSlot::Click) {
        if (ack_click_) return;
        timer_.apply(Timer::Op::Toggle, false, 0, now_ms_);
        return;
    }
    const int dir = gesture.enc == EncSlot::Cw ? 1 : -1;
    switch (timer_.state()) {
        case Timer::State::Idle: timer_.step_preset(dir); break;
        case Timer::State::Running: go(Screen::Home); break;  // leave the page; the timer goes on
        case Timer::State::Paused: timer_.reset(); break;
        case Timer::State::Finished: break;
    }
}

// The profile action `timer` (and the Timer screen) land here.
void App::timer_action(const Action& action) {
    timer_.apply(static_cast<Timer::Op>(action.sub), action.amount == 1, action.code, now_ms_);
    switch (timer_.state()) {
        case Timer::State::Running: show_toast(timer_.pomodoro() ? "Pomodoro" : "Timer on"); break;
        case Timer::State::Paused: show_toast("Paused"); break;
        default: show_toast("Timer off"); break;
    }
}

// Advance the timer; when a phase ends wake the display (a standby screen must not hide the alarm) and say so.
void App::update_timer(uint32_t now_ms) {
    const Timer::Event event = timer_.tick(now_ms);
    if (event == Timer::Event::None) return;
    last_input_ms_ = now_ms;
    if (event == Timer::Event::Finished)
        show_toast("Time!");
    else
        show_toast(timer_.phase() == Timer::Phase::Work        ? "Focus!"
                   : timer_.phase() == Timer::Phase::LongBreak ? "Long break"
                                                               : "Break");
}

// Text and numbers the display needs for the Home ring and the Timer screen.
void App::fill_timer(uint32_t now_ms) {
    const Timer::State state = timer_.state();
    snap_.timer_state        = static_cast<uint8_t>(state);
    snap_.timer_phase        = static_cast<uint8_t>(timer_.phase());
    snap_.timer_fraction     = timer_.fraction_left(now_ms);
    if (state == Timer::State::Idle) {
        const uint32_t preset_s = timer_.selected_seconds();
        format_clock(preset_s ? preset_s : cfg::kPomodoroWorkS, snap_.timer_time, sizeof(snap_.timer_time));
        copy_str(snap_.timer_caption, sizeof(snap_.timer_caption), preset_s ? "Timer" : "Pomodoro");
        return;
    }
    if (state == Timer::State::Finished) {
        copy_str(snap_.timer_time, sizeof(snap_.timer_time), "0:00");
        copy_str(snap_.timer_caption, sizeof(snap_.timer_caption), "Time!");
        return;
    }
    format_clock(timer_.remaining_s(now_ms), snap_.timer_time, sizeof(snap_.timer_time));
    switch (timer_.phase()) {
        case Timer::Phase::Countdown: copy_str(snap_.timer_caption, sizeof(snap_.timer_caption), "Timer"); break;
        case Timer::Phase::Work:
            std::snprintf(snap_.timer_caption, sizeof(snap_.timer_caption), "Focus %u/%u", timer_.cycle() + 1u,
                          static_cast<unsigned>(cfg::kPomodoroCycles));
            break;
        case Timer::Phase::Break: copy_str(snap_.timer_caption, sizeof(snap_.timer_caption), "Break"); break;
        case Timer::Phase::LongBreak: copy_str(snap_.timer_caption, sizeof(snap_.timer_caption), "Long break"); break;
    }
}

// ------------------------------------------------------------------------------------------
// Profiles and settings
// ------------------------------------------------------------------------------------------

// Make profile #index the active one: parse it, tell the gesture engine which keys have a `hold`
// action, remember it in settings, give the executor its context, tell the web app, show a toast.
// Tell the gesture engine what the active profile defines: which keys have a hold, how many taps each key
// understands, and the combos.
void App::configure_gestures() {
    for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
        const KeyBinding& key_binding = active_.keys[key_index];
        gestures_.set_key_has_hold(key_index, key_binding.hold.type != ActionType::None);
        gestures_.set_key_taps(key_index, key_binding.tap3.type != ActionType::None   ? 3
                                          : key_binding.tap2.type != ActionType::None ? 2
                                                                                      : 1);
    }
    gestures_.clear_combos();
    for (uint8_t combo_index = 0; combo_index < active_.ncombos; ++combo_index)
        gestures_.set_combo(combo_index, active_.combos[combo_index].key_a, active_.combos[combo_index].key_b);
}

bool App::activate_index(uint8_t index) {
    if (index >= store_.count() || !store_.load(index, &g_loaded)) {
        show_toast("Load error");
        return false;
    }
    if (booted_ && index != active_index_) {
        ++stats_.profile_switches;
        stats_.dirty = true;
    }
    active_       = g_loaded;
    active_index_ = index;
    configure_gestures();
    if (std::strcmp(settings_.active, active_.id) != 0) {
        copy_str(settings_.active, sizeof(settings_.active), active_.id);
        settings_.dirty = true;
    }
    exec_.set_context(&active_, settings_.os, settings_.layout);
    GestureEngine::Timing timing;
    timing.long_press_ms = settings_.long_press_ms;
    timing.key_hold_ms   = settings_.key_hold_ms;
    timing.combo_ms      = settings_.combo_ms;
    timing.tap_ms        = settings_.tap_ms;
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
    // A repeating macro never ends by itself: a profile change (or a reload of the active one) stops it.
    if (exec_.looping() && (pending_reload_ || pending_switch_)) exec_.stop_macro();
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
    timing.combo_ms      = settings_.combo_ms;
    timing.tap_ms        = settings_.tap_ms;
    gestures_.set_timing(timing);
    snap_.brightness = settings_.brightness;
    snap_.rotation   = settings_.rotation;
    snap_.home_style = settings_.home_style;
    timer_.set_custom(settings_.timer_presets, settings_.ntimer_presets);
    snap_.timer_color_work = settings_.timer_work;
    snap_.timer_color_rest = settings_.timer_rest;
    snap_.timer_color_done = settings_.timer_done;
    snap_.standby_style    = settings_.standby_style;
    copy_str(snap_.standby_text, sizeof(snap_.standby_text), settings_.standby_text);
    snap_.standby_color = settings_.standby_color;
    snap_.standby_level = settings_.standby_level;
}

// Rows of the on-device settings screen, top to bottom. Brightness and Dim only exist when the display module has a
// backlight pin (cfg::kLcdHasBacklightPin): without one they would do nothing.
App::SettingsItem App::settings_item(uint8_t row) const {
    static constexpr SettingsItem kAllItems[] = {SettingsItem::Os,
                                                 SettingsItem::Layout,
                                                 SettingsItem::Brightness,
                                                 SettingsItem::Dim,
                                                 SettingsItem::Off,
                                                 SettingsItem::Rotation,
                                                 SettingsItem::Home,
                                                 SettingsItem::HomeTimeout,
                                                 SettingsItem::ReleaseTrigger,
                                                 SettingsItem::Stats,
                                                 SettingsItem::UpdateFirmware,
                                                 SettingsItem::Info};
    uint8_t                       shown       = 0;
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
                          : settings.home_style == 3 ? "map"
                                                     : "icon");
            break;
        case SettingsItem::HomeTimeout:
            if (settings.home_timeout_s)
                std::snprintf(out, cap, "Auto home  %us", settings.home_timeout_s);
            else
                std::snprintf(out, cap, "Auto home  off");
            break;
        case SettingsItem::ReleaseTrigger:
            std::snprintf(out, cap, "Trigger  %s", settings.release_trigger ? "release" : "press");
            break;
        case SettingsItem::Stats: std::snprintf(out, cap, "Statistics"); break;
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
        case SettingsItem::Home: settings.home_style = static_cast<uint8_t>((settings.home_style + 4 + dir) % 4); break;
        case SettingsItem::HomeTimeout:
            settings.home_timeout_s = step_value(kHomeTimeoutSteps, settings.home_timeout_s, dir);
            break;
        case SettingsItem::ReleaseTrigger:
            settings.release_trigger = !settings.release_trigger;
            if (!settings.release_trigger) clear_armed_keys();
            break;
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
    else if (timer_keeps_screen())
        power = Power::Active;  // a running timer must stay readable: no screensaver
    else if (settings_.off_s && idle >= settings_.off_s * 1000u)
        power = Power::Off;
    else if (settings_.dim_s && idle >= settings_.dim_s * 1000u)
        power = Power::Dim;
    snap_.power = power;
}

// Any screen other than Home goes back to Home after settings.home_timeout_s without input (0 = never); with a timer
// running it goes to the Timer page instead.
// Not while the knob is held (the selector and the long press are in progress).
void App::update_home_timeout(uint32_t now_ms) {
    if (settings_.home_timeout_s == 0 || enc_down_) return;
    // With a timer running (or its "Time!" showing) the place to rest is the Timer page, not the Home screen.
    const Screen resting = timer_keeps_screen() ? Screen::Timer : Screen::Home;
    if (snap_.screen == resting) return;
    if (!reached(now_ms, last_input_ms_ + settings_.home_timeout_s * 1000u)) return;
    snap_.settings_editing = false;
    confirm_update_        = false;
    go(resting);
}

// A running timer (or one that just finished and waits to be dismissed) keeps the display awake and on its page.
bool App::timer_keeps_screen() const {
    return timer_.state() == Timer::State::Running || timer_.state() == Timer::State::Finished;
}

// Count the powered-on seconds and write /stats.json every kStatsSaveEveryS (never while a macro is typing:
// a flash write pauses the other core).
void App::update_stats(uint32_t now_ms) {
    while (reached(now_ms, stats_second_ms_ + 1000u)) {
        stats_second_ms_ += 1000u;
        ++stats_.powered_s;
        stats_.dirty = true;
    }
    if (stats_.dirty && !exec_.busy() && reached(now_ms, stats_saved_ms_ + kStatsSaveEveryS * 1000u)) {
        stats_save(fs_, &stats_);
        stats_saved_ms_ = now_ms;
    }
}

// ---- trigger at release ---------------------------------------------------------------------------------

bool App::any_armed() const {
    for (const ArmedKey& armed_key : armed_)
        if (armed_key.armed) return true;
    return false;
}

void App::count_key(uint8_t key) {
    if (key < cfg::kKeyCount) ++stats_.key_presses[key];
    stats_.dirty = true;
}

// A key went down: remember what it would do and show it on the display. Nothing is sent yet.
void App::arm_key(uint8_t key, KeySlot slot) {
    armed_[key].armed     = true;
    armed_[key].cancelled = false;
    armed_[key].slot      = slot;
    armed_[key].combo     = false;
    refresh_preview();
}

// A combo went down (its first key carries the armed state, as the executor slot does).
void App::arm_combo(uint8_t combo_index) {
    const uint8_t key       = active_.combos[combo_index].key_a;
    armed_[key]             = ArmedKey();
    armed_[key].armed       = true;
    armed_[key].combo       = true;
    armed_[key].combo_index = combo_index;
    refresh_preview();
}

const Action& App::armed_action(uint8_t key) const {
    return armed_[key].combo ? active_.combos[armed_[key].combo_index].action : key_action(key, armed_[key].slot);
}

// A key went up. If it was armed (and not cancelled) its action runs now, as a quick press + release.
void App::finish_key(uint8_t key, uint32_t now_ms) {
    if (key >= cfg::kKeyCount || (!armed_[key].armed && !armed_[key].cancelled)) return;
    const bool fire =
        armed_[key].armed && !armed_[key].cancelled && (snap_.screen == Screen::Home || snap_.screen == Screen::Timer);
    const bool    was_combo = armed_[key].combo;
    const Action& action    = armed_action(key);
    const uint8_t partner   = was_combo ? active_.combos[armed_[key].combo_index].key_b : key;
    const KeySlot slot      = armed_[key].slot;
    armed_[key]             = ArmedKey();
    if (fire && action.type != ActionType::None) {
        set_exec_note(slot, was_combo, action, now_ms);
        key_lit_until_[key] = now_ms + cfg::kKeyLitMs;  // the map lights the key that has just run
        if (was_combo) key_lit_until_[partner] = now_ms + cfg::kKeyLitMs;
        count_key(key);
        if (was_combo) count_key(partner);
        if (!was_combo && active_.keys[key].label[0]) show_toast(active_.keys[key].label);
        if (!remote_test_) exec_.pulse(key, action, now_ms);
    }
    refresh_preview();
}

// Turning the knob while keys are held: they stay down but will do nothing when released.
void App::cancel_armed_keys() {
    for (ArmedKey& armed_key : armed_) {
        if (armed_key.armed) armed_key.cancelled = true;
    }
    refresh_preview();
}

void App::clear_armed_keys() {
    for (ArmedKey& armed_key : armed_)
        armed_key = ArmedKey();
    refresh_preview();
}

// Fill the preview shown over Home: the last armed key, or "Cancelled", or nothing.
void App::refresh_preview() {
    int armed_key = -1;
    int cancelled = -1;
    for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
        if (armed_[key_index].armed && !armed_[key_index].cancelled) armed_key = key_index;
        if (armed_[key_index].armed && armed_[key_index].cancelled) cancelled = key_index;
    }
    snap_.preview_line1[0] = snap_.preview_line2[0] = '\0';
    if (armed_key >= 0) {
        const KeySlot slot = armed_[armed_key].slot;
        snap_.preview      = 1;
        if (armed_[armed_key].combo) {
            const Combo& combo = active_.combos[armed_[armed_key].combo_index];
            std::snprintf(snap_.preview_line1, sizeof(snap_.preview_line1), "K%u + K%u", combo.key_a + 1u,
                          combo.key_b + 1u);
        } else {
            std::snprintf(snap_.preview_line1, sizeof(snap_.preview_line1), "%s%s",
                          active_.keys[armed_key].label[0] ? active_.keys[armed_key].label : "Key",
                          slot == KeySlot::Hold   ? " (hold)"
                          : slot == KeySlot::Fn   ? " (Fn)"
                          : slot == KeySlot::Tap2 ? " (x2)"
                          : slot == KeySlot::Tap3 ? " (x3)"
                                                  : "");
        }
        describe_action(armed_action(static_cast<uint8_t>(armed_key)), active_, snap_.preview_line2,
                        sizeof(snap_.preview_line2));
    } else if (cancelled >= 0) {
        snap_.preview = 2;
        copy_str(snap_.preview_line1, sizeof(snap_.preview_line1), "Cancelled");
    } else {
        snap_.preview = 0;
    }
}

// "x2 F10", "hold Pause", "fn Next prof", "combo Mute": the gesture and what it runs, for the line under the map.
void App::make_note(KeySlot slot, bool combo, const Action& action, char* out, size_t cap) const {
    const char* prefix = combo                   ? "combo "
                         : slot == KeySlot::Hold ? "hold "
                         : slot == KeySlot::Tap2 ? "x2 "
                         : slot == KeySlot::Tap3 ? "x3 "
                         : slot == KeySlot::Fn   ? "fn "
                                                 : "";
    char        description[40];
    describe_action(action, active_, description, sizeof(description));
    std::snprintf(out, cap, "%s%s", prefix, description);
}

void App::set_exec_note(KeySlot slot, bool combo, const Action& action, uint32_t now_ms) {
    make_note(slot, combo, action, exec_note_, sizeof(exec_note_));
    exec_note_until_ = now_ms + cfg::kMapNoteMs;
}

// The map used as Home (home style "map", and we are on Home). There the long press of the knob must not open the menu:
// it only holds the Fn layer, so the map can be looked at as long as wanted. The menu opens with press + rotate.
bool App::map_home() const {
    return snap_.screen == Screen::Home && !enc_button_profiles_;
}

void App::update_gesture_mode() {
    gestures_.set_long_press_opens_menu(!map_home());
}

// Light a key on the map (home style "map") while it is held; it stays lit a moment after the release.
void App::light_key(uint8_t key, uint32_t now_ms) {
    if (key >= cfg::kKeyCount) return;
    key_down_[key]      = true;
    key_lit_until_[key] = now_ms + cfg::kKeyLitMs;
}

// A toast is shown when toast_seq changes, so the same text twice in a row still re-appears.
void App::show_toast(const char* text) {
    copy_str(snap_.toast, sizeof(snap_.toast), text);
    ++snap_.toast_seq;
}

void App::go(Screen screen) {
    snap_.screen   = screen;
    snap_.sel_menu = false;
    map_fn_        = false;
    if (any_armed() || snap_.preview) clear_armed_keys();
}

// Copy what the UI shows into the snapshot. The map/settings texts are only built while those screens are open.
void App::refresh_snapshot() {
    snap_.connected   = connected_;
    snap_.remote_test = remote_test_;
    copy_str(snap_.name, sizeof(snap_.name), active_.name);
    snap_.icon  = active_.icon;
    snap_.color = active_.color;
    copy_str(snap_.icon_id, sizeof(snap_.icon_id), active_.icon_id);
    snap_.icon_gen = icons_ ? icons_->generation() : 0;
    // The screensaver icon: its own, or (when none is chosen) the active profile's.
    if (settings_.standby_icon == kIconNone) {
        snap_.standby_icon = active_.icon;
        copy_str(snap_.standby_icon_id, sizeof(snap_.standby_icon_id), active_.icon_id);
    } else {
        snap_.standby_icon = settings_.standby_icon;
        copy_str(snap_.standby_icon_id, sizeof(snap_.standby_icon_id), settings_.standby_icon_id);
    }
    copy_str(snap_.enc_label, sizeof(snap_.enc_label), active_.encoder.label);
    const bool map_as_home = snap_.screen == Screen::Home;  // the peek: the map while the knob is held
    if (snap_.screen == Screen::Map || map_as_home) {
        // The Map screen shows the Fn layer after the long press; the map used as Home while the knob is held.
        snap_.map_fn_layer =
            map_as_home ? enc_down_ && reached(now_ms_, enc_down_since_ms_ + cfg::kFnShowMs) : map_fn_ && enc_down_;
        for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
            copy_str(snap_.map_labels[key_index], sizeof(snap_.map_labels[key_index]), active_.keys[key_index].label);
            snap_.map_icons[key_index] = active_.keys[key_index].icon;
            copy_str(snap_.map_icon_ids[key_index], sizeof(snap_.map_icon_ids[key_index]),
                     active_.keys[key_index].icon_id);
            snap_.map_colors[key_index] =
                active_.keys[key_index].has_color ? 0xFF000000u | active_.keys[key_index].color : 0u;
            fn_label(active_.keys[key_index].fn, active_, snap_.map_fn_labels[key_index],
                     sizeof(snap_.map_fn_labels[key_index]));
            uint8_t state = kKeyIdle;
            if (armed_[key_index].armed)
                state = armed_[key_index].cancelled ? kKeyCancelled : kKeyArmed;
            else if (key_down_[key_index] || static_cast<int32_t>(key_lit_until_[key_index] - now_ms_) > 0)
                state = kKeyLit;
            snap_.map_state[key_index] = map_as_home ? state : static_cast<uint8_t>(kKeyIdle);
            // Which other actions the key has: hold, double tap, triple tap, a combo with another key.
            const KeyBinding& binding = active_.keys[key_index];
            uint8_t           extras  = 0;
            if (binding.hold.type != ActionType::None) extras |= kExtraHold;
            if (binding.tap2.type != ActionType::None) extras |= kExtraTap2;
            if (binding.tap3.type != ActionType::None) extras |= kExtraTap3;
            for (uint8_t combo_index = 0; combo_index < active_.ncombos; ++combo_index) {
                if (active_.combos[combo_index].key_a == key_index || active_.combos[combo_index].key_b == key_index)
                    extras |= kExtraCombo;
            }
            snap_.map_extras[key_index] = extras;
        }
    }
    // The line under the map: what a held (armed) key will do, else what has just run; both with their gesture.
    snap_.map_note[0] = '\0';
    if (map_as_home) {
        int armed_key = -1;
        for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
            if (armed_[key_index].armed && !armed_[key_index].cancelled) armed_key = key_index;
        }
        if (armed_key >= 0) {
            make_note(armed_[armed_key].slot, armed_[armed_key].combo, armed_action(static_cast<uint8_t>(armed_key)),
                      snap_.map_note, sizeof(snap_.map_note));
        } else if (static_cast<int32_t>(exec_note_until_ - now_ms_) > 0) {
            copy_str(snap_.map_note, sizeof(snap_.map_note), exec_note_);
        }
    }
    if (snap_.screen == Screen::Stats) fill_stats_page();
    fill_timer(now_ms_);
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

// ------------------------------------------------------------------------------------------
// Statistics screen
// ------------------------------------------------------------------------------------------

// Fill the current page of the Stats screen: pages 0 (time) and 1 (usage) are label/value rows, page 2 is the
// use of each key (heat map, 0..100 relative to the busiest key).
void App::fill_stats_page() {
    auto row = [this](uint8_t index, const char* label, const char* value) {
        copy_str(snap_.stats_label[index], sizeof(snap_.stats_label[index]), label);
        copy_str(snap_.stats_value[index], sizeof(snap_.stats_value[index]), value);
    };
    for (uint8_t row_index = 0; row_index < kStatsRows; ++row_index)
        snap_.stats_label[row_index][0] = snap_.stats_value[row_index][0] = '\0';
    char value[14];
    if (snap_.stats_page == 0) {
        copy_str(snap_.stats_title, sizeof(snap_.stats_title), "Time");
        format_duration(stats_.powered_s, value, sizeof(value));
        // Session = time since this boot (the powered time also counts earlier sessions)
        char session[14];
        format_duration(static_cast<uint32_t>((stats_second_ms_ - boot_ms_) / 1000u), session, sizeof(session));
        row(0, "This session", session);
        row(1, "Total on", value);
        std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(stats_.boots));
        row(2, "Power-ups", value);
        if (settings_.off_s) {
            std::snprintf(value, sizeof(value), "%us", settings_.off_s);
            row(3, "Standby after", value);
        }
    } else if (snap_.stats_page == 1) {
        copy_str(snap_.stats_title, sizeof(snap_.stats_title), "Usage");
        std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(stats_.total_key_presses()));
        row(0, "Key presses", value);
        const int busiest = stats_.busiest_key();
        if (busiest >= 0) {
            char count[8];
            format_count(stats_.key_presses[busiest], count, sizeof(count));
            std::snprintf(value, sizeof(value), "K%c (%s)", static_cast<char>('1' + busiest), count);
            row(1, "Top key", value);
        }
        std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(stats_.knob_steps));
        row(2, "Knob steps", value);
        std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(stats_.knob_clicks));
        row(3, "Knob clicks", value);
        std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(stats_.profile_switches));
        row(4, "Profile swaps", value);
    } else {
        copy_str(snap_.stats_title, sizeof(snap_.stats_title), "Keys");
        const int      busiest = stats_.busiest_key();
        const uint32_t top     = busiest >= 0 ? stats_.key_presses[busiest] : 1;
        for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
            snap_.stats_heat[key_index] = static_cast<uint8_t>(stats_.key_presses[key_index] * 100u / top);
            format_count(stats_.key_presses[key_index], snap_.stats_heat_text[key_index],
                         sizeof(snap_.stats_heat_text[key_index]));
        }
    }
}
