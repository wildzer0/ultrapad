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
            gesture.slot  = KeySlot::Tap;
            gesture.index = key_index;
            push(gesture);
            key_[key_index] = KeyState::Idle;
        }
    }
    if (enc_ == EncState::Pressed && now_ms - enc_t_ >= timing_.long_press_ms) {
        GestureEvent gesture;
        gesture.type = GestureEvent::Type::MenuOpen;
        push(gesture);
        enc_ = EncState::Cancelled;  // the release that follows must do nothing
    }
}

// A key goes down or up. Press: ignored while choosing a profile; with the encoder held it is the
// Fn layer (and cancels the encoder's click); with a `hold` action it waits to see tap or hold;
// otherwise the tap fires at once. Release: end of whichever press it was; a quick release of a
// key that has a hold action fires the tap now and releases it after tap_pulse_ms.
void GestureEngine::key_event(uint8_t key_index, bool down, uint32_t now_ms) {
    if (key_index >= cfg::kKeyCount) return;
    tick(now_ms);
    GestureEvent gesture;
    gesture.index = key_index;

    if (down) {
        if (key_[key_index] != KeyState::Idle) return;
        if (enc_ == EncState::Selector) {
            key_[key_index] = KeyState::Ignored;  // keys do nothing while choosing a profile
        } else if (enc_ == EncState::Pressed || enc_ == EncState::FnMode) {
            enc_            = EncState::FnMode;  // cancels click and long press
            key_[key_index] = KeyState::FnHeld;
            gesture.type    = GestureEvent::Type::KeyPress;
            gesture.slot    = KeySlot::Fn;
            push(gesture);
        } else if (has_hold_[key_index]) {
            key_[key_index]   = KeyState::PendingHold;
            key_t_[key_index] = now_ms;
        } else {
            key_[key_index] = KeyState::TapHeld;
            gesture.type    = GestureEvent::Type::KeyPress;
            gesture.slot    = KeySlot::Tap;
            push(gesture);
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
        case KeyState::PendingHold:  // quick release: a tap, pressed for a minimum time
            gesture.type = GestureEvent::Type::KeyPress;
            gesture.slot = KeySlot::Tap;
            push(gesture);
            key_[key_index]   = KeyState::PulseTap;
            key_t_[key_index] = now_ms + timing_.tap_pulse_ms;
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
