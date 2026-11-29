/**
 * @file gesture.cpp
 * @brief See gesture.h.
 */
#include "input/gesture.h"

void GestureEngine::push(const GestureEvent& e) {
  const uint8_t next = static_cast<uint8_t>((head_ + 1) % kQueueSize);
  if (next == tail_) return;  // queue full: drop (cannot happen at human speeds)
  queue_[head_] = e;
  head_ = next;
}

bool GestureEngine::pop(GestureEvent* out) {
  if (tail_ == head_) return false;
  *out = queue_[tail_];
  tail_ = static_cast<uint8_t>((tail_ + 1) % kQueueSize);
  return true;
}

bool GestureEngine::any_key_active() const {
  for (uint8_t i = 0; i < cfg::kKeyCount; ++i) {
    if (key_[i] != KeyState::Idle) return true;
  }
  return false;
}

void GestureEngine::tick(uint32_t now_ms) {
  for (uint8_t i = 0; i < cfg::kKeyCount; ++i) {
    if (key_[i] == KeyState::PendingHold && now_ms - key_t_[i] >= timing_.key_hold_ms) {
      GestureEvent e;
      e.type = GestureEvent::Type::KeyPress;
      e.slot = KeySlot::Hold;
      e.index = i;
      push(e);
      key_[i] = KeyState::HoldHeld;
    } else if (key_[i] == KeyState::PulseTap && now_ms - key_t_[i] < 0x80000000u) {
      // key_t_ holds the release time here; (now - release_time) < 2^31 means "reached".
      GestureEvent e;
      e.type = GestureEvent::Type::KeyRelease;
      e.slot = KeySlot::Tap;
      e.index = i;
      push(e);
      key_[i] = KeyState::Idle;
    }
  }
  if (enc_ == EncState::Pressed && now_ms - enc_t_ >= timing_.long_press_ms) {
    GestureEvent e;
    e.type = GestureEvent::Type::MenuOpen;
    push(e);
    enc_ = EncState::Cancelled;  // the release that follows must do nothing
  }
}

void GestureEngine::key_event(uint8_t i, bool down, uint32_t now_ms) {
  if (i >= cfg::kKeyCount) return;
  tick(now_ms);
  GestureEvent e;
  e.index = i;

  if (down) {
    if (key_[i] != KeyState::Idle) return;
    if (enc_ == EncState::Selector) {
      key_[i] = KeyState::Ignored;  // keys do nothing while choosing a profile
    } else if (enc_ == EncState::Pressed || enc_ == EncState::FnMode) {
      enc_ = EncState::FnMode;  // cancels click and long press
      key_[i] = KeyState::FnHeld;
      e.type = GestureEvent::Type::KeyPress;
      e.slot = KeySlot::Fn;
      push(e);
    } else if (has_hold_[i]) {
      key_[i] = KeyState::PendingHold;
      key_t_[i] = now_ms;
    } else {
      key_[i] = KeyState::TapHeld;
      e.type = GestureEvent::Type::KeyPress;
      e.slot = KeySlot::Tap;
      push(e);
    }
    return;
  }

  // Release
  switch (key_[i]) {
    case KeyState::FnHeld:
    case KeyState::TapHeld:
    case KeyState::HoldHeld:
      e.type = GestureEvent::Type::KeyRelease;
      e.slot = key_[i] == KeyState::FnHeld ? KeySlot::Fn
               : key_[i] == KeyState::HoldHeld ? KeySlot::Hold
                                               : KeySlot::Tap;
      push(e);
      key_[i] = KeyState::Idle;
      break;
    case KeyState::PendingHold:  // quick release: a tap, pressed for a minimum time
      e.type = GestureEvent::Type::KeyPress;
      e.slot = KeySlot::Tap;
      push(e);
      key_[i] = KeyState::PulseTap;
      key_t_[i] = now_ms + timing_.tap_pulse_ms;
      break;
    case KeyState::Ignored:
      key_[i] = KeyState::Idle;
      break;
    default:
      break;
  }
}

void GestureEngine::encoder_rotate(int8_t dir, uint32_t now_ms) {
  tick(now_ms);
  GestureEvent e;
  e.dir = dir;
  switch (enc_) {
    case EncState::Idle:
      e.type = GestureEvent::Type::EncoderTrigger;
      e.enc = dir > 0 ? EncSlot::Cw : EncSlot::Ccw;
      push(e);
      break;
    case EncState::Pressed:
      enc_ = EncState::Selector;
      e.type = GestureEvent::Type::SelectorOpen;
      push(e);
      e.type = GestureEvent::Type::SelectorStep;
      push(e);
      break;
    case EncState::Selector:
      e.type = GestureEvent::Type::SelectorStep;
      push(e);
      break;
    default:
      break;  // Fn mode or cancelled: rotation is ignored
  }
}

void GestureEngine::encoder_button(bool down, uint32_t now_ms) {
  tick(now_ms);
  GestureEvent e;
  if (down) {
    if (enc_ != EncState::Idle) return;
    enc_t_ = now_ms;
    enc_ = any_key_active() ? EncState::Cancelled : EncState::Pressed;
    return;
  }
  switch (enc_) {
    case EncState::Pressed:
      e.type = GestureEvent::Type::EncoderTrigger;
      e.enc = EncSlot::Click;
      push(e);
      break;
    case EncState::Selector:
      e.type = GestureEvent::Type::SelectorConfirm;
      push(e);
      break;
    default:
      break;
  }
  enc_ = EncState::Idle;
}
