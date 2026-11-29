/**
 * @file executor.cpp
 * @brief See executor.h.
 */
#include "actions/executor.h"

#include <cstring>

#include "config.h"

namespace {
// 32-bit wrap-safe "now has reached t".
bool reached(uint32_t now, uint32_t t) { return static_cast<int32_t>(now - t) >= 0; }
}  // namespace

void Executor::send_keyboard() {
  uint8_t mods = 0;
  uint8_t keys[6] = {};
  uint8_t n = 0;
  for (const Src& s : src_) {
    if (!s.active) continue;
    mods = static_cast<uint8_t>(mods | s.mods);
    for (uint8_t i = 0; i < s.nkeys && n < 6; ++i) {
      bool dup = false;
      for (uint8_t k = 0; k < n; ++k) dup = dup || keys[k] == s.keys[i];
      if (!dup) keys[n++] = s.keys[i];
    }
  }
  hid_.keyboard(mods, keys);
}

void Executor::send_consumer() {
  uint16_t usage = 0;
  for (const Src& s : src_) {
    if (s.active && s.consumer) usage = s.consumer;
  }
  hid_.consumer(usage);
}

void Executor::send_mouse_buttons() {
  uint8_t b = 0;
  for (const Src& s : src_) {
    if (s.active) b = static_cast<uint8_t>(b | s.buttons);
  }
  hid_.mouse(b, 0, 0);
}

void Executor::press(uint8_t source, const Action& a, uint32_t now_ms) {
  if (source >= kSourceCount) return;
  Src& s = src_[source];
  switch (a.type) {
    case ActionType::Keys:
      s = Src();
      s.active = true;
      s.mods = hidkeys::resolve_mods(a.mods, os_);
      s.nkeys = a.nkeys;
      std::memcpy(s.keys, a.keys, sizeof(s.keys));
      send_keyboard();
      break;
    case ActionType::Media:
      s = Src();
      s.active = true;
      s.consumer = a.code;
      send_consumer();
      break;
    case ActionType::Mouse:
      if (a.sub == static_cast<uint8_t>(MouseKind::Click)) {
        s = Src();
        s.active = true;
        s.buttons = static_cast<uint8_t>(a.code);
        send_mouse_buttons();
      } else if (a.sub == static_cast<uint8_t>(MouseKind::Scroll)) {
        hid_.mouse(0, static_cast<int8_t>(a.amount), 0);
      } else {
        hid_.mouse(0, 0, static_cast<int8_t>(a.amount));
      }
      break;
    case ActionType::Text:
    case ActionType::Seq:
      if (macro_active_ || !profile_) break;  // one macro at a time
      if (a.type == ActionType::Text) {
        solo_ = a;
        start_macro(&solo_, 1, now_ms);
      } else {
        start_macro(profile_->steps + a.off, a.len, now_ms);
      }
      break;
    case ActionType::Profile:
      host_.switch_profile(static_cast<ProfileTarget>(a.sub),
                           profile_ ? profile_->pool + a.off : nullptr, a.len);
      break;
    case ActionType::Delay:
    case ActionType::None:
      break;
  }
}

void Executor::release(uint8_t source) {
  if (source >= kSourceCount || !src_[source].active) return;
  const bool had_keys = src_[source].nkeys > 0 || src_[source].mods;
  const bool had_consumer = src_[source].consumer != 0;
  const bool had_buttons = src_[source].buttons != 0;
  src_[source] = Src();
  if (had_keys) send_keyboard();
  if (had_consumer) send_consumer();
  if (had_buttons) send_mouse_buttons();
}

void Executor::pulse(uint8_t source, const Action& a, uint32_t now_ms) {
  if (source >= kSourceCount) return;
  press(source, a, now_ms);
  if (src_[source].active) {
    pulse_pending_[source] = true;
    pulse_at_[source] = now_ms + cfg::kTapPulseMs;
  }
}

void Executor::release_all() {
  macro_active_ = false;
  for (uint8_t i = 0; i < kSourceCount; ++i) {
    src_[i] = Src();
    pulse_pending_[i] = false;
  }
  send_keyboard();
  send_consumer();
  send_mouse_buttons();
}

void Executor::start_macro(const Action* items, uint16_t count, uint32_t now_ms) {
  items_ = items;
  count_ = count;
  index_ = 0;
  phase_ = Phase::Next;
  next_at_ = now_ms;
  macro_active_ = true;
}

void Executor::tick(uint32_t now_ms) {
  for (uint8_t i = 0; i < kSourceCount; ++i) {
    if (pulse_pending_[i] && reached(now_ms, pulse_at_[i])) {
      pulse_pending_[i] = false;
      release(i);
    }
  }
  if (macro_active_ && reached(now_ms, next_at_)) step(now_ms);
}

void Executor::step(uint32_t now_ms) {
  Src& m = src_[kMacroSource];
  switch (phase_) {
    case Phase::Next: {
      if (index_ >= count_) {
        macro_active_ = false;
        return;
      }
      const Action& a = items_[index_];
      switch (a.type) {
        case ActionType::Keys:
        case ActionType::Media:
          press(kMacroSource, a, now_ms);
          phase_ = Phase::ReleaseStep;
          next_at_ = now_ms + cfg::kTapPulseMs;
          return;
        case ActionType::Mouse:
          press(kMacroSource, a, now_ms);
          if (m.active) {
            phase_ = Phase::ReleaseStep;
            next_at_ = now_ms + cfg::kTapPulseMs;
            return;
          }
          break;  // scroll is one-shot
        case ActionType::Text:
          text_ = profile_ ? profile_->pool + a.off : nullptr;
          text_pos_ = 0;
          text_end_ = text_ ? a.len : 0;
          phase_ = Phase::TextPress;
          return;
        case ActionType::Delay:
          next_at_ = now_ms + static_cast<uint32_t>(a.amount);
          break;
        case ActionType::Profile:
          press(kMacroSource, a, now_ms);
          break;
        default:
          break;
      }
      ++index_;
      return;
    }
    case Phase::ReleaseStep:
      release(kMacroSource);
      ++index_;
      phase_ = Phase::Next;
      next_at_ = now_ms + cfg::kTapPulseMs;
      return;
    case Phase::TextPress: {
      while (text_pos_ < text_end_) {
        uint32_t cp = 0;
        text_pos_ = static_cast<uint16_t>(text_pos_ + utf8_next(text_ + text_pos_, text_end_ - text_pos_, &cp));
        KeyStroke ks;
        if (!char_to_stroke(layout_, cp, &ks)) continue;  // not typeable here: skip it
        m = Src();
        m.active = true;
        m.mods = ks.mods;
        m.nkeys = 1;
        m.keys[0] = ks.usage;
        send_keyboard();
        phase_ = Phase::TextRelease;
        next_at_ = now_ms + cfg::kTypeIntervalMs;
        return;
      }
      ++index_;  // text finished
      phase_ = Phase::Next;
      return;
    }
    case Phase::TextRelease:
      release(kMacroSource);
      phase_ = Phase::TextPress;
      next_at_ = now_ms + cfg::kTypeIntervalMs;
      return;
  }
}
