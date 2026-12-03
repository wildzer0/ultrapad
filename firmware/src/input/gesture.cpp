/**
 * @file gesture.cpp
 * @brief See gesture.h.
 */
#include "input/gesture.h"

// Output queue (small ring buffer): App pops the gestures after every input. At human speed it never fills.
void GestureEngine::push(const GestureEvent& gesture) {
    const uint8_t next = static_cast<uint8_t>((head_ + 1) % kQueueSize);
    if (next == tail_) return;  // queue full: drop (cannot happen at human speeds)
    queue_[head_] = gesture;
    head_         = next;
}

bool GestureEngine::pop(GestureEvent* out) {
    if (tail_ == head_) return false;
    *out  = queue_[tail_];
    tail_ = static_cast<uint8_t>((tail_ + 1) % kQueueSize);
    return true;
}

void GestureEngine::set_combo(uint8_t combo, uint8_t key_a, uint8_t key_b) {
    if (combo >= kMaxCombos || key_a >= cfg::kKeyCount || key_b >= cfg::kKeyCount || key_a == key_b) return;
    combo_a_[combo] = key_a;
    combo_b_[combo] = key_b;
    if (combo >= combo_count_) combo_count_ = static_cast<uint8_t>(combo + 1);
}

// The combo that `key_index` belongs to whose OTHER key is in `partner_state`, or -1.
int GestureEngine::combo_with(uint8_t key_index, KeyState partner_state) const {
    for (uint8_t combo = 0; combo < combo_count_; ++combo) {
        const uint8_t partner = combo_a_[combo] == key_index   ? combo_b_[combo]
                                : combo_b_[combo] == key_index ? combo_a_[combo]
                                                               : 0xFF;
        if (partner != 0xFF && key_[partner] == partner_state) return combo;
    }
    return -1;
}

// Start a pulse of `slot` for the key: press now, release tap_pulse_ms later (done by tick()).
void GestureEngine::fire_pulse(uint8_t key_index, KeySlot slot, uint32_t now_ms) {
    GestureEvent gesture;
    gesture.type           = GestureEvent::Type::KeyPress;
    gesture.slot           = slot;
    gesture.index          = key_index;
    pulse_slot_[key_index] = slot;
    push(gesture);
    key_[key_index]   = KeyState::PulseTap;
    key_t_[key_index] = now_ms + timing_.tap_pulse_ms;
}

// A key press that is not part of a combo (or whose combo did not happen): the original rules.
// `pressed_at_ms` is when the key really went down (a combo wait may have delayed this call).
void GestureEngine::begin_press(uint8_t key_index, uint32_t pressed_at_ms) {
    key_t_[key_index]     = pressed_at_ms;
    tap_count_[key_index] = 0;
    if (has_hold_[key_index]) {
        key_[key_index] = KeyState::PendingHold;
    } else if (max_taps_[key_index] > 1) {
        key_[key_index] = KeyState::MultiDown;
    } else {
        key_[key_index] = KeyState::TapHeld;
        GestureEvent gesture;
        gesture.type  = GestureEvent::Type::KeyPress;
        gesture.slot  = KeySlot::Tap;
        gesture.index = key_index;
        push(gesture);
    }
}

// True while some key is being held (the encoder button then cannot start a click/menu).
bool GestureEngine::any_key_active() const {
    for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
        if (key_[key_index] != KeyState::Idle) return true;
    }
    return false;
}

// Time-driven transitions. Called by every entry point and by App::tick, so they happen on time
// even without input:  key held >= key_hold_ms -> `hold` action;  tap pulse over -> release;
// encoder held >= long_press_ms (no rotation, no key) -> MenuOpen.
void GestureEngine::tick(uint32_t now_ms) {
    for (uint8_t key_index = 0; key_index < cfg::kKeyCount; ++key_index) {
        if (key_[key_index] == KeyState::PendingHold && now_ms - key_t_[key_index] >= timing_.key_hold_ms) {
            GestureEvent gesture;
            gesture.type  = GestureEvent::Type::KeyPress;
            gesture.slot  = KeySlot::Hold;
            gesture.index = key_index;
            push(gesture);
            key_[key_index] = KeyState::HoldHeld;
        } else if (key_[key_index] == KeyState::PulseTap && now_ms - key_t_[key_index] < 0x80000000u) {
            // key_t_ holds the release time here; (now - release_time) < 2^31 means "reached".
            GestureEvent gesture;
            gesture.type  = GestureEvent::Type::KeyRelease;
            gesture.slot  = pulse_slot_[key_index];
            gesture.index = key_index;
            push(gesture);
            key_[key_index] = KeyState::Idle;
        } else if (key_[key_index] == KeyState::PendingCombo && now_ms - key_t_[key_index] >= timing_.combo_ms) {
            begin_press(key_index, key_t_[key_index]);  // the partner did not come: an ordinary press, a bit late
        } else if (key_[key_index] == KeyState::MultiWait && now_ms - key_t_[key_index] < 0x80000000u) {
            // key_t_ is the deadline: no further tap came, run the action of the taps counted so far.
            const uint8_t taps = tap_count_[key_index];
            fire_pulse(key_index, taps >= 3 ? KeySlot::Tap3 : taps == 2 ? KeySlot::Tap2 : KeySlot::Tap, now_ms);
        }
    }
    if (enc_ == EncState::Pressed && now_ms - enc_t_ >= timing_.long_press_ms) {
        if (!long_press_opens_menu_) {
            enc_ =
                EncState::LongHeld;  // no click any more, but a key is still Fn and rotation still opens the selector
            return;
        }
        GestureEvent gesture;
        gesture.type = GestureEvent::Type::MenuOpen;
        push(gesture);
        enc_ = EncState::Cancelled;  // the release that follows must do nothing
    }
}

// A key goes down or up. Press: ignored while choosing a profile; with the encoder held it is the
// Fn layer (and cancels the encoder's click); a key of a combo first waits up to combo_ms for its partner;
// otherwise begin_press() applies the tap / hold / multi-tap rules. Release: end of whichever press it was; a quick
// release of a key with a hold action (or with several taps) is a tap, counted or fired as a short pulse.
void GestureEngine::key_event(uint8_t key_index, bool down, uint32_t now_ms) {
    if (key_index >= cfg::kKeyCount) return;
    tick(now_ms);
    GestureEvent gesture;
    gesture.index = key_index;

    if (down) {
        if (key_[key_index] == KeyState::MultiWait) {  // one more tap of a double / triple tap
            key_[key_index] = KeyState::MultiDown;
            return;
        }
        if (key_[key_index] != KeyState::Idle) return;
        if (enc_ == EncState::Selector) {
            key_[key_index] = KeyState::Ignored;  // keys do nothing while choosing a profile
        } else if (enc_ == EncState::Pressed || enc_ == EncState::LongHeld || enc_ == EncState::FnMode) {
            enc_            = EncState::FnMode;  // cancels click and long press
            key_[key_index] = KeyState::FnHeld;
            gesture.type    = GestureEvent::Type::KeyPress;
            gesture.slot    = KeySlot::Fn;
            push(gesture);
        } else if (const int combo = combo_with(key_index, KeyState::PendingCombo); combo >= 0) {
            // The partner is already waiting: that is the combo. Neither key acts on its own.
            const uint8_t partner = combo_a_[combo] == key_index ? combo_b_[combo] : combo_a_[combo];
            key_[key_index]       = KeyState::ComboHeld;
            key_[partner]         = KeyState::ComboHeld;
            combo_of_[key_index]  = static_cast<uint8_t>(combo);
            combo_of_[partner]    = static_cast<uint8_t>(combo);
            gesture.type          = GestureEvent::Type::ComboPress;
            gesture.index         = static_cast<uint8_t>(combo);
            push(gesture);
        } else if (combo_with(key_index, KeyState::Idle) >= 0) {
            key_[key_index]   = KeyState::PendingCombo;  // might be half of a combo
            key_t_[key_index] = now_ms;
        } else {
            begin_press(key_index, now_ms);
        }
        return;
    }

    // Release
    switch (key_[key_index]) {
        case KeyState::FnHeld:
        case KeyState::TapHeld:
        case KeyState::HoldHeld:
            gesture.type = GestureEvent::Type::KeyRelease;
            gesture.slot = key_[key_index] == KeyState::FnHeld     ? KeySlot::Fn
                           : key_[key_index] == KeyState::HoldHeld ? KeySlot::Hold
                                                                   : KeySlot::Tap;
            push(gesture);
            key_[key_index] = KeyState::Idle;
            break;
        case KeyState::PendingCombo:  // released before the partner came: an ordinary press, now over
            if (has_hold_[key_index] || max_taps_[key_index] > 1) {
                begin_press(key_index, key_t_[key_index]);
                key_event(key_index, false, now_ms);
            } else {
                fire_pulse(key_index, KeySlot::Tap, now_ms);  // a quick tap: pressed for the minimum time
            }
            break;
        case KeyState::ComboHeld: {
            const uint8_t combo   = combo_of_[key_index];
            const uint8_t partner = combo_a_[combo] == key_index ? combo_b_[combo] : combo_a_[combo];
            gesture.type          = GestureEvent::Type::ComboRelease;
            gesture.index         = combo;
            push(gesture);
            key_[key_index] = KeyState::Idle;
            key_[partner]   = KeyState::Ignored;  // still down: it must not act when it goes up
            break;
        }
        case KeyState::PendingHold:
        case KeyState::MultiDown:
            ++tap_count_[key_index];
            if (tap_count_[key_index] >= max_taps_[key_index] ||
                (max_taps_[key_index] <= 1)) {  // last tap we understand (or a plain quick tap): act now
                fire_pulse(key_index,
                           tap_count_[key_index] >= 3   ? KeySlot::Tap3
                           : tap_count_[key_index] == 2 ? KeySlot::Tap2
                                                        : KeySlot::Tap,
                           now_ms);
            } else {
                key_[key_index]   = KeyState::MultiWait;  // maybe another tap is coming
                key_t_[key_index] = now_ms + timing_.tap_ms;
            }
            break;
        case KeyState::Ignored: key_[key_index] = KeyState::Idle; break;
        default: break;
    }
}

// One detent of rotation. Alone it is the profile action; while the button is held (and nothing
// else happened) it opens the selector; further steps move it. Ignored in Fn mode / after cancel.
void GestureEngine::encoder_rotate(int8_t dir, uint32_t now_ms) {
    tick(now_ms);
    GestureEvent gesture;
    gesture.dir = dir;
    switch (enc_) {
        case EncState::Idle:
            gesture.type = GestureEvent::Type::EncoderTrigger;
            gesture.enc  = dir > 0 ? EncSlot::Cw : EncSlot::Ccw;
            push(gesture);
            break;
        case EncState::Pressed:
        case EncState::LongHeld:
            enc_         = EncState::Selector;
            gesture.type = GestureEvent::Type::SelectorOpen;
            push(gesture);
            gesture.type = GestureEvent::Type::SelectorStep;
            push(gesture);
            break;
        case EncState::Selector:
            gesture.type = GestureEvent::Type::SelectorStep;
            push(gesture);
            break;
        default: break;  // Fn mode or cancelled: rotation is ignored
    }
}

// The encoder button. Press starts Pressed (or Cancelled if a key is held). Release decides:
// Pressed -> click, Selector -> confirm the chosen profile, anything else -> nothing.
// Rules in SPEC.md 3.1; every branch is covered by test_gesture.cpp.
void GestureEngine::encoder_button(bool down, uint32_t now_ms) {
    tick(now_ms);
    GestureEvent gesture;
    if (down) {
        if (enc_ != EncState::Idle) return;
        enc_t_ = now_ms;
        enc_   = any_key_active() ? EncState::Cancelled : EncState::Pressed;
        return;
    }
    switch (enc_) {
        case EncState::Pressed:
            gesture.type = GestureEvent::Type::EncoderTrigger;
            gesture.enc  = EncSlot::Click;
            push(gesture);
            break;
        case EncState::Selector:
            gesture.type = GestureEvent::Type::SelectorConfirm;
            push(gesture);
            break;
        default: break;
    }
    enc_ = EncState::Idle;
}
