/**
 * @file executor.cpp
 * @brief See executor.h.
 */
#include "actions/executor.h"

#include <cstring>

#include "config.h"

namespace {
// 32-bit wrap-safe "now has reached t".
bool reached(uint32_t now, uint32_t deadline_ms) {
    return static_cast<int32_t>(now - deadline_ms) >= 0;
}
}  // namespace

// Keyboard report = union of every active source. Each source (a key, the knob, the macro
// runner) owns its own set of pressed keys, so two physical keys held together both stay down and
// releasing one never releases the other's keys. HID boot reports hold 6 keys: extra ones are
// dropped, duplicates are sent once.
void Executor::send_keyboard() {
    uint8_t mods      = 0;
    uint8_t keys[6]   = {};
    uint8_t key_count = 0;
    for (const Src& source : src_) {
        if (!source.active) continue;
        mods = static_cast<uint8_t>(mods | source.mods);
        for (uint8_t key_index = 0; key_index < source.nkeys && key_count < 6; ++key_index) {
            bool is_duplicate = false;
            for (uint8_t seen_index = 0; seen_index < key_count; ++seen_index)
                is_duplicate = is_duplicate || keys[seen_index] == source.keys[key_index];
            if (!is_duplicate) keys[key_count++] = source.keys[key_index];
        }
    }
    hid_.keyboard(mods, keys);
}

// Consumer (media) report: a single usage at a time, the last active source wins.
void Executor::send_consumer() {
    uint16_t usage = 0;
    for (const Src& source : src_) {
        if (source.active && source.consumer) usage = source.consumer;
    }
    hid_.consumer(usage);
}

// Mouse buttons are OR-ed across sources; movement fields are always 0 here (scroll is sent
// as a one-shot report in press()).
void Executor::send_mouse_buttons() {
    uint8_t buttons = 0;
    for (const Src& source : src_) {
        if (source.active) buttons = static_cast<uint8_t>(buttons | source.buttons);
    }
    hid_.mouse(buttons, 0, 0);
}

// Start an action for `source`. Keys/media/mouse-click stay "down" until release(); scroll is a
// one-shot report; text and sequences hand over to the macro runner (tick()/step()).
void Executor::press(uint8_t source, const Action& action, uint32_t now_ms) {
    if (source >= kSourceCount) return;
    Src& source_state = src_[source];
    switch (action.type) {
        case ActionType::Keys:
            source_state        = Src();
            source_state.active = true;
            // PRIMARY becomes Ctrl or GUI here, according to the OS chosen in the settings.
            source_state.mods  = hidkeys::resolve_mods(action.mods, os_);
            source_state.nkeys = action.nkeys;
            std::memcpy(source_state.keys, action.keys, sizeof(source_state.keys));
            send_keyboard();
            break;
        case ActionType::Media:
            source_state          = Src();
            source_state.active   = true;
            source_state.consumer = action.code;
            send_consumer();
            break;
        case ActionType::Mouse:
            if (action.sub == static_cast<uint8_t>(MouseKind::Click)) {
                source_state         = Src();
                source_state.active  = true;
                source_state.buttons = static_cast<uint8_t>(action.code);
                send_mouse_buttons();
            } else if (action.sub == static_cast<uint8_t>(MouseKind::Scroll)) {
                hid_.mouse(0, static_cast<int8_t>(action.amount), 0);
            } else {
                hid_.mouse(0, 0, static_cast<int8_t>(action.amount));
            }
            break;
        case ActionType::Text:
        case ActionType::Seq:
            // The same source pressing a toggle loop again stops it.
            if (macro_active_ && loop_ == SeqLoop::Toggle && owner_ == source && action.type == ActionType::Seq &&
                action.sub == static_cast<uint8_t>(SeqLoop::Toggle)) {
                stop_macro();
                break;
            }
            // Macros are not queued: a second one pressed while the first runs is ignored.
            if (macro_active_ || !profile_) break;  // one macro at a time
            if (action.type == ActionType::Text) {
                solo_ = action;
                start_macro(&solo_, 1, now_ms);
            } else {
                SeqLoop loop = static_cast<SeqLoop>(action.sub);
                if (loop == SeqLoop::Held && pulsing_) loop = SeqLoop::Once;  // a pulse has no "held" to wait for
                start_macro(profile_->steps + action.off, action.len, now_ms, source, loop,
                            action.amount > 1 ? static_cast<uint16_t>(action.amount) : 1);
            }
            break;
        case ActionType::Profile:
            // Profile switches are only REQUESTED here; App applies them once the executor is idle
            // (deferred switch), so the profile data a macro reads is never replaced under it.
            host_.switch_profile(static_cast<ProfileTarget>(action.sub),
                                 profile_ ? profile_->pool + action.off : nullptr, action.len);
            break;
        case ActionType::Timer: host_.timer_action(action); break;
        case ActionType::Delay:
        case ActionType::None: break;
    }
}

// Release everything `source` was holding and send only the reports that actually change.
void Executor::release(uint8_t source) {
    // A "while held" loop ends with the key that started it.
    if (macro_active_ && loop_ == SeqLoop::Held && source == owner_) stop_macro();
    if (source >= kSourceCount || !src_[source].active) return;
    const bool had_keys     = src_[source].nkeys > 0 || src_[source].mods;
    const bool had_consumer = src_[source].consumer != 0;
    const bool had_buttons  = src_[source].buttons != 0;
    src_[source]            = Src();
    if (had_keys) send_keyboard();
    if (had_consumer) send_consumer();
    if (had_buttons) send_mouse_buttons();
}

// Press now and release after cfg::kTapPulseMs (used for knob rotation and quick taps: the host
// needs to see the key down for at least one USB poll).
void Executor::pulse(uint8_t source, const Action& action, uint32_t now_ms) {
    if (source >= kSourceCount) return;
    pulsing_ = true;
    press(source, action, now_ms);
    pulsing_ = false;
    if (src_[source].active) {
        pulse_pending_[source] = true;
        pulse_at_[source]      = now_ms + cfg::kTapPulseMs;
    }
}

// Panic button: drop every key and abort any macro (profile change, USB suspend).
void Executor::release_all() {
    macro_active_ = false;
    loop_         = SeqLoop::Once;
    for (uint8_t source_index = 0; source_index < kSourceCount; ++source_index) {
        src_[source_index]           = Src();
        pulse_pending_[source_index] = false;
    }
    send_keyboard();
    send_consumer();
    send_mouse_buttons();
}

// Begin stepping through `count` actions starting at `items` (steps of a seq, or a single text).
void Executor::stop_macro() {
    if (!macro_active_) return;
    macro_active_ = false;
    loop_         = SeqLoop::Once;
    release(kMacroSource);
}

void Executor::start_macro(const Action* items, uint16_t count, uint32_t now_ms, uint8_t owner, SeqLoop loop,
                           uint16_t rounds) {
    loop_         = loop;
    owner_        = owner;
    rounds_left_  = rounds > 0 ? static_cast<uint16_t>(rounds - 1) : 0;
    items_        = items;
    count_        = count;
    index_        = 0;
    phase_        = Phase::Next;
    next_at_      = now_ms;
    macro_active_ = true;
}

// Call every main-loop iteration: ends pending pulses and advances the running macro.
void Executor::tick(uint32_t now_ms) {
    for (uint8_t source_index = 0; source_index < kSourceCount; ++source_index) {
        if (pulse_pending_[source_index] && reached(now_ms, pulse_at_[source_index])) {
            pulse_pending_[source_index] = false;
            release(source_index);
        }
    }
    if (macro_active_ && reached(now_ms, next_at_)) step(now_ms);
}

// One state-machine step of the macro runner:
//   Next        -> start the next item (press a key, begin typing a text, wait, switch profile)
//   ReleaseStep -> release the key/media/button of the previous item, then continue
//   TextPress   -> press the next typeable character of a text
//   TextRelease -> release it, wait kTypeIntervalMs, then go on
// Never blocks: every wait is "do nothing until next_at_", so scanning and USB keep running.
void Executor::step(uint32_t now_ms) {
    Src& macro_source = src_[kMacroSource];
    switch (phase_) {
        case Phase::Next: {
            if (index_ >= count_) {
                // End of the steps: start another round (after a short gap) or finish.
                if (loop_ != SeqLoop::Once || rounds_left_ > 0) {
                    if (loop_ == SeqLoop::Once) --rounds_left_;
                    index_   = 0;
                    next_at_ = now_ms + cfg::kLoopGapMs;
                    return;
                }
                macro_active_ = false;
                return;
            }
            const Action& action = items_[index_];
            switch (action.type) {
                case ActionType::Keys:
                case ActionType::Media:
                    press(kMacroSource, action, now_ms);
                    phase_   = Phase::ReleaseStep;
                    next_at_ = now_ms + cfg::kTapPulseMs;
                    return;
                case ActionType::Mouse:
                    press(kMacroSource, action, now_ms);
                    if (macro_source.active) {
                        phase_   = Phase::ReleaseStep;
                        next_at_ = now_ms + cfg::kTapPulseMs;
                        return;
                    }
                    // scroll was already sent by press(): nothing to hold, move on
                    break;  // scroll is one-shot
                case ActionType::Text:
                    text_     = profile_ ? profile_->pool + action.off : nullptr;
                    text_pos_ = 0;
                    text_end_ = text_ ? action.len : 0;
                    phase_    = Phase::TextPress;
                    return;
                case ActionType::Delay: next_at_ = now_ms + static_cast<uint32_t>(action.amount); break;
                case ActionType::Profile:
                case ActionType::Timer: press(kMacroSource, action, now_ms); break;
                default: break;
            }
            ++index_;
            return;
        }
        case Phase::ReleaseStep:
            release(kMacroSource);
            ++index_;
            phase_   = Phase::Next;
            next_at_ = now_ms + cfg::kTapPulseMs;
            return;
        case Phase::TextPress: {
            while (text_pos_ < text_end_) {
                uint32_t codepoint = 0;
                text_pos_ =
                    static_cast<uint16_t>(text_pos_ + utf8_next(text_ + text_pos_, text_end_ - text_pos_, &codepoint));
                KeyStroke stroke;
                // Characters the selected layout cannot type (e.g. needing Option on it-mac) are skipped.
                if (!char_to_stroke(layout_, codepoint, &stroke)) continue;  // not typeable here: skip it
                macro_source         = Src();
                macro_source.active  = true;
                macro_source.mods    = stroke.mods;
                macro_source.nkeys   = 1;
                macro_source.keys[0] = stroke.usage;
                send_keyboard();
                phase_   = Phase::TextRelease;
                next_at_ = now_ms + cfg::kTypeIntervalMs;
                return;
            }
            ++index_;  // text finished
            phase_ = Phase::Next;
            return;
        }
        case Phase::TextRelease:
            release(kMacroSource);
            phase_   = Phase::TextPress;
            next_at_ = now_ms + cfg::kTypeIntervalMs;
            return;
    }
}
