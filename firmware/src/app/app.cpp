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

bool reached(uint32_t now, uint32_t t) { return static_cast<int32_t>(now - t) >= 0; }

// Allowed values (seconds, 0 = never) for the Dim / Off rows of the settings screen; editing steps through them.
const uint16_t kDimSteps[] = {0, 10, 30, 60, 120, 300};
const uint16_t kOffSteps[] = {0, 60, 120, 300, 600, 1800};

template <size_t N>
// Index of the step closest to an arbitrary stored value (settings.json may hold any number).
size_t nearest_step(const uint16_t (&steps)[N], uint16_t v) {
  size_t best = 0;
  for (size_t i = 1; i < N; ++i) {
    const int d1 = static_cast<int>(steps[i]) - v, d0 = static_cast<int>(steps[best]) - v;
    if ((d1 < 0 ? -d1 : d1) < (d0 < 0 ? -d0 : d0)) best = i;
  }
  return best;
}

template <size_t N>
uint16_t step_value(const uint16_t (&steps)[N], uint16_t current, int8_t dir) {
  const int i = static_cast<int>(nearest_step(steps, current)) + dir;
  return steps[i < 0 ? 0 : (i >= static_cast<int>(N) ? N - 1 : i)];
}

void copy_str(char* dst, size_t cap, const char* src) { std::snprintf(dst, cap, "%s", src); }

/** Short label for the Fn layer of the map. */
void fn_label(const Action& a, const Profile& p, char* out, size_t cap) {
  if (a.type == ActionType::None) { copy_str(out, cap, "-"); return; }
  if (a.type == ActionType::Profile) {
    copy_str(out, cap, a.sub == static_cast<uint8_t>(ProfileTarget::Prev) ? "Prev prof" : "Next prof");
    return;
  }
  char tmp[48];
  describe_action(a, p, tmp, sizeof(tmp));
  copy_str(out, cap, tmp);  // truncated by snprintf to the label size
}

}  // namespace

// App owns everything that happens on core 0 after the raw inputs: gestures, the executor, profiles,
// settings and the protocol handler. The members are wired together here (ExecHost = this).
App::App(Storage& fs, HidSink& hid)
    : fs_(fs), store_(fs_, settings_), exec_(hid, *this), protocol_(store_, settings_, fs_, *this) {}

// ------------------------------------------------------------------------------------------
// Boot
// ------------------------------------------------------------------------------------------

// Boot: load settings, scan the stored profiles, activate the one saved as active (falling back to
// the first loadable one if it is corrupt), then publish the first UI snapshot.
void App::init(uint32_t now_ms) {
  settings_load(fs_, &settings_);
  store_.begin();
  int idx = store_.index_of(settings_.active, std::strlen(settings_.active));
  if (idx < 0) idx = 0;
  if (!activate_index(static_cast<uint8_t>(idx))) {
    // Corrupt active profile: try the others before giving up.
    for (uint8_t i = 0; i < store_.count(); ++i) {
      if (activate_index(i)) break;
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
  HostEvent ev;
  ev.kind = HostEvent::Kind::Key;
  ev.index = index;
  ev.down = down;
  push_event(ev);
  gestures_.key_event(index, down, now_ms);
  pump(now_ms);
  update_power(now_ms);
  publish();
}

void App::on_encoder_rotate(int8_t dir, uint32_t now_ms) {
  last_input_ms_ = now_ms;
  HostEvent ev;
  ev.kind = HostEvent::Kind::Encoder;
  ev.dir = dir;
  push_event(ev);
  gestures_.encoder_rotate(dir, now_ms);
  pump(now_ms);
  update_power(now_ms);
  publish();
}

void App::on_encoder_button(bool down, uint32_t now_ms) {
  last_input_ms_ = now_ms;
  enc_down_ = down;
  HostEvent ev;
  ev.kind = HostEvent::Kind::EncoderButton;
  ev.down = down;
  push_event(ev);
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
  connected_ = connected;
  snap_.connected = connected;
  publish();
}

// Small ring buffer (16) of events for the web app: when full the newest is dropped, never the input path blocked.
bool App::pop_event(HostEvent* out) {
  if (ev_tail_ == ev_head_) return false;
  *out = events_[ev_tail_];
  ev_tail_ = static_cast<uint8_t>((ev_tail_ + 1) % 16);
  return true;
}

void App::push_event(const HostEvent& e) {
  if (!connected_) return;  // nobody is listening
  const uint8_t next = static_cast<uint8_t>((ev_head_ + 1) % 16);
  if (next == ev_tail_) return;  // full: drop the newest
  events_[ev_head_] = e;
  ev_head_ = next;
}

// ------------------------------------------------------------------------------------------
// Gesture dispatch
// ------------------------------------------------------------------------------------------

// Drain the gesture queue into dispatch(), then apply a profile switch if one was requested.
void App::pump(uint32_t now_ms) {
  GestureEvent e;
  while (gestures_.pop(&e)) dispatch(e, now_ms);
  apply_pending_switch();
}

const Action& App::key_action(uint8_t key, KeySlot slot) const {
  const KeyBinding& kb = active_.keys[key];
  return slot == KeySlot::Tap ? kb.tap : slot == KeySlot::Hold ? kb.hold : kb.fn;
}

const Action& App::enc_action(EncSlot slot) const {
  return slot == EncSlot::Cw ? active_.encoder.cw : slot == EncSlot::Ccw ? active_.encoder.ccw
                                                                         : active_.encoder.click;
}

// Route a gesture according to the current screen. THE place to change what a gesture does.
// With cfg::kEncoderButtonSelectsProfile the Home screen turns the encoder click / long press into
// next / previous profile and ignores the selector and the menu (see dispatch_home).
void App::dispatch(const GestureEvent& e, uint32_t now_ms) {
  // A key release always reaches the executor, whatever the screen: nothing may stay stuck.
  if (e.type == GestureEvent::Type::KeyRelease) exec_.release(e.index);

  switch (snap_.screen) {
    case Screen::Home: dispatch_home(e, now_ms); break;
    case Screen::Selector:
      if (e.type == GestureEvent::Type::SelectorStep && snap_.sel_count > 0) {
        const int n = snap_.sel_count;
        snap_.sel_index = static_cast<uint8_t>(((snap_.sel_index + e.dir) % n + n) % n);
        copy_str(snap_.sel_name, sizeof(snap_.sel_name), store_.meta(snap_.sel_index).name);
      } else if (e.type == GestureEvent::Type::SelectorConfirm) {
        if (snap_.sel_index != active_index_) activate_index(snap_.sel_index);
        go(Screen::Home);
      }
      break;
    case Screen::Menu: dispatch_menu(e); break;
    case Screen::Settings: dispatch_settings(e); break;
    case Screen::Test: dispatch_test(e); break;
    case Screen::Map: dispatch_map(e); break;
  }
}

void App::step_profile(int dir) {
  const int n = store_.count();
  if (n < 2) return;
  activate_index(static_cast<uint8_t>(((active_index_ + dir) % n + n) % n));
}

void App::dispatch_home(const GestureEvent& e, uint32_t now_ms) {
  switch (e.type) {
    case GestureEvent::Type::KeyPress: {
      const Action& a = key_action(e.index, e.slot);
      if (a.type == ActionType::None) break;
      if (active_.keys[e.index].label[0]) show_toast(active_.keys[e.index].label);
      if (!remote_test_) exec_.press(e.index, a, now_ms);
      break;
    }
    case GestureEvent::Type::EncoderTrigger: {
      if (enc_button_profiles_ && e.enc == EncSlot::Click) {  // button = next profile
        step_profile(+1);
        break;
      }
      const Action& a = enc_action(e.enc);
      if (a.type == ActionType::None) break;
      if (active_.encoder.label[0] && e.enc == EncSlot::Click) show_toast(active_.encoder.label);
      if (!remote_test_) exec_.pulse(Executor::kEncoderSource, a, now_ms);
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
      for (uint8_t i = 0; i < store_.count(); ++i) {
        snap_.sel_icons[i] = store_.meta(i).icon;
        snap_.sel_colors[i] = store_.meta(i).color;
      }
      copy_str(snap_.sel_name, sizeof(snap_.sel_name), store_.meta(snap_.sel_index).name);
      go(Screen::Selector);
      break;
    default:
      break;
  }
}

void App::dispatch_menu(const GestureEvent& e) {
  if (e.type == GestureEvent::Type::MenuOpen) { go(Screen::Home); return; }
  if (e.type != GestureEvent::Type::EncoderTrigger) return;
  if (e.enc == EncSlot::Cw) snap_.menu_index = static_cast<uint8_t>((snap_.menu_index + 1) % kMenuItems);
  else if (e.enc == EncSlot::Ccw) snap_.menu_index = static_cast<uint8_t>((snap_.menu_index + kMenuItems - 1) % kMenuItems);
  else {
    switch (snap_.menu_index) {
      case 0: go(Screen::Map); break;
      case 1:
        snap_.test_line1[0] = snap_.test_line2[0] = '\0';
        go(Screen::Test);
        break;
      case 2:
        snap_.settings_row = 0;
        snap_.settings_editing = false;
        confirm_update_ = false;
        go(Screen::Settings);
        break;
      default: go(Screen::Home); break;
    }
  }
}

// Settings screen: rotate = move/change, click = start/stop editing a row, long press = back to the menu.
// Row 7 ("Update FW") needs two clicks in a row to ask for the bootloader.
void App::dispatch_settings(const GestureEvent& e) {
  if (e.type == GestureEvent::Type::MenuOpen) {
    snap_.settings_editing = false;
    confirm_update_ = false;
    go(Screen::Menu);
    return;
  }
  if (e.type != GestureEvent::Type::EncoderTrigger) return;
  const int8_t dir = e.enc == EncSlot::Cw ? 1 : -1;
  if (e.enc != EncSlot::Click) {
    confirm_update_ = false;
    if (snap_.settings_editing) {
      settings_edit(snap_.settings_row, dir);
    } else {
      snap_.settings_row = static_cast<uint8_t>((snap_.settings_row + kSettingsRows + dir) % kSettingsRows);
    }
    return;
  }
  if (snap_.settings_row == 7) {  // Update firmware: ask twice
    if (confirm_update_) bootloader_requested_ = true;
    confirm_update_ = !confirm_update_;
  } else if (snap_.settings_row <= 6) {
    snap_.settings_editing = !snap_.settings_editing;
  }
}

// Test screen: shows what a key/knob WOULD do (nothing is sent to the PC), for checking a profile.
void App::dispatch_test(const GestureEvent& e) {
  char desc[40];
  switch (e.type) {
    case GestureEvent::Type::KeyPress: {
      const Action& a = key_action(e.index, e.slot);
      const char* slot = e.slot == KeySlot::Tap ? "" : e.slot == KeySlot::Hold ? " hold" : " fn";
      std::snprintf(snap_.test_line1, sizeof(snap_.test_line1), "K%u%s %s", e.index + 1u, slot,
                    active_.keys[e.index].label);
      describe_action(a, active_, desc, sizeof(desc));
      copy_str(snap_.test_line2, sizeof(snap_.test_line2), desc);
      break;
    }
    case GestureEvent::Type::EncoderTrigger: {
      const Action& a = enc_action(e.enc);
      const char* n = e.enc == EncSlot::Cw ? "cw" : e.enc == EncSlot::Ccw ? "ccw" : "click";
      std::snprintf(snap_.test_line1, sizeof(snap_.test_line1), "ENC %s %s", n, active_.encoder.label);
      describe_action(a, active_, desc, sizeof(desc));
      copy_str(snap_.test_line2, sizeof(snap_.test_line2), desc);
      break;
    }
    case GestureEvent::Type::MenuOpen:
      go(Screen::Menu);
      break;
    default:
      break;
  }
}

// Map screen: the 9 labels, switching to the Fn labels while the encoder is held.
void App::dispatch_map(const GestureEvent& e) {
  // Holding the encoder shows the Fn layer, so a long press must not exit; a click does.
  if (e.type == GestureEvent::Type::EncoderTrigger && e.enc == EncSlot::Click) go(Screen::Menu);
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
  active_ = g_loaded;
  active_index_ = index;
  for (uint8_t i = 0; i < cfg::kKeyCount; ++i) {
    gestures_.set_key_has_hold(i, active_.keys[i].hold.type != ActionType::None);
  }
  if (std::strcmp(settings_.active, active_.id) != 0) {
    copy_str(settings_.active, sizeof(settings_.active), active_.id);
    settings_.dirty = true;
  }
  exec_.set_context(&active_, settings_.os, settings_.layout);

  HostEvent ev;
  ev.kind = HostEvent::Kind::ProfileChanged;
  copy_str(ev.id, sizeof(ev.id), active_.id);
  push_event(ev);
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
    pending_reload_ = false;
    const int idx = store_.index_of(active_.id, std::strlen(active_.id));
    if (idx < 0 || !activate_index(static_cast<uint8_t>(idx))) activate_index(0);
  }
  if (!pending_switch_) return;
  pending_switch_ = false;
  const int n = store_.count();
  if (n == 0) return;
  int idx = active_index_;
  if (pending_target_ == ProfileTarget::Next) idx = (idx + 1) % n;
  else if (pending_target_ == ProfileTarget::Prev) idx = (idx + n - 1) % n;
  else idx = store_.index_of(pending_id_, std::strlen(pending_id_));
  if (idx >= 0 && idx != active_index_) activate_index(static_cast<uint8_t>(idx));
}

// Same, requested by the web app (`activate`): checked first so the reply can be an error.
bool App::activate_profile(const char* id, size_t len) {
  const int idx = store_.index_of(id, len);
  if (idx < 0) return false;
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
void App::set_remote_test(bool on) {
  remote_test_ = on;
  if (on) exec_.release_all();
  snap_.remote_test = on;
  publish();
}

void App::settings_changed() {
  apply_settings();
  publish();
}

// Push the settings that other parts need (executor OS/layout, display values via the snapshot).
void App::apply_settings() {
  exec_.set_context(&active_, settings_.os, settings_.layout);
  snap_.brightness = settings_.brightness;
  snap_.rotation = settings_.rotation;
  snap_.home_style = settings_.home_style;
}

// Text of each row of the on-device settings screen.
void App::settings_row_text(uint8_t row, char* out, size_t cap) const {
  const Settings& s = settings_;
  switch (row) {
    case 0: std::snprintf(out, cap, "OS  %s", s.os == hidkeys::HostOs::Mac ? "mac" : s.os == hidkeys::HostOs::Linux ? "linux" : "win"); break;
    case 1: std::snprintf(out, cap, "Layout  %s", s.layout == Layout::ItWin ? "it-win" : s.layout == Layout::ItMac ? "it-mac" : "us"); break;
    case 2: std::snprintf(out, cap, "Bright  %u%%", s.brightness); break;
    case 3: if (s.dim_s) std::snprintf(out, cap, "Dim  %us", s.dim_s); else std::snprintf(out, cap, "Dim  never"); break;
    case 4: if (s.off_s) std::snprintf(out, cap, "Off  %us", s.off_s); else std::snprintf(out, cap, "Off  never"); break;
    case 5: std::snprintf(out, cap, "Rotate  %u", s.rotation); break;
    case 6: std::snprintf(out, cap, "Home  %s", s.home_style == 1 ? "name" : s.home_style == 2 ? "big" : "icon"); break;
    case 7: std::snprintf(out, cap, "%s", confirm_update_ ? "Sure? click" : "Update FW"); break;
    default: std::snprintf(out, cap, "FW %s p%d", kFwVersion, kProto); break;
  }
}

// Change one setting by one step (enum values wrap around, numbers are clamped).
void App::settings_edit(uint8_t row, int8_t dir) {
  Settings& s = settings_;
  switch (row) {
    case 0: s.os = static_cast<hidkeys::HostOs>((static_cast<int>(s.os) + 3 + dir) % 3); break;
    case 1: s.layout = static_cast<Layout>((static_cast<int>(s.layout) + 3 + dir) % 3); break;
    case 2: {
      int b = s.brightness + dir * 5;
      s.brightness = static_cast<uint8_t>(b < 5 ? 5 : b > 100 ? 100 : b);
      break;
    }
    case 3: s.dim_s = step_value(kDimSteps, s.dim_s, dir); break;
    case 4: s.off_s = step_value(kOffSteps, s.off_s, dir); break;
    case 5: s.rotation = s.rotation == 0 ? 180 : 0; break;
    case 6: s.home_style = static_cast<uint8_t>((s.home_style + 3 + dir) % 3); break;
    default: return;
  }
  s.dirty = true;
  apply_settings();
}

// ------------------------------------------------------------------------------------------
// Power, toast, snapshot
// ------------------------------------------------------------------------------------------

// Display power state from idle time and USB suspend: Active -> Dim -> Off.
void App::update_power(uint32_t now_ms) {
  const uint32_t idle = now_ms - last_input_ms_;
  Power p = Power::Active;
  if (usb_suspended_) p = Power::Off;
  else if (settings_.off_s && idle >= settings_.off_s * 1000u) p = Power::Off;
  else if (settings_.dim_s && idle >= settings_.dim_s * 1000u) p = Power::Dim;
  snap_.power = p;
}

// A toast is shown when toast_seq changes, so the same text twice in a row still re-appears.
void App::show_toast(const char* text) {
  copy_str(snap_.toast, sizeof(snap_.toast), text);
  ++snap_.toast_seq;
}

void App::go(Screen s) { snap_.screen = s; }

// Copy what the UI shows into the snapshot. The map/settings texts are only built while those screens are open.
void App::refresh_snapshot() {
  snap_.connected = connected_;
  snap_.remote_test = remote_test_;
  copy_str(snap_.name, sizeof(snap_.name), active_.name);
  snap_.icon = active_.icon;
  snap_.color = active_.color;
  copy_str(snap_.enc_label, sizeof(snap_.enc_label), active_.encoder.label);
  if (snap_.screen == Screen::Map) {
    snap_.map_fn_layer = enc_down_;
    for (uint8_t i = 0; i < cfg::kKeyCount; ++i) {
      copy_str(snap_.map_labels[i], sizeof(snap_.map_labels[i]), active_.keys[i].label);
      fn_label(active_.keys[i].fn, active_, snap_.map_fn_labels[i], sizeof(snap_.map_fn_labels[i]));
    }
  }
  if (snap_.screen == Screen::Settings) {
    for (uint8_t r = 0; r < kSettingsRows; ++r) settings_row_text(r, snap_.settings_text[r], sizeof(snap_.settings_text[r]));
  }
}

// Publish the snapshot to core 1 with a seqlock: seq is odd while writing, even when consistent.
// No locks, so core 0 never waits for the display core.
void App::publish() {
  refresh_snapshot();
  const uint32_t s = seq_.load(std::memory_order_relaxed);
  seq_.store(s + 1, std::memory_order_release);  // odd: writing
  std::atomic_thread_fence(std::memory_order_release);
  shadow_ = snap_;
  std::atomic_thread_fence(std::memory_order_release);
  seq_.store(s + 2, std::memory_order_release);  // even: consistent
}

// Core 1: copy the last consistent snapshot, retrying if core 0 was writing meanwhile.
void App::read_snapshot(UiSnapshot* out) const {
  for (;;) {
    const uint32_t s1 = seq_.load(std::memory_order_acquire);
    if (s1 & 1u) continue;
    *out = shadow_;
    std::atomic_thread_fence(std::memory_order_acquire);
    if (seq_.load(std::memory_order_relaxed) == s1) return;
  }
}
