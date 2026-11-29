// Unit tests for GestureEngine: every rule of SPEC.md 3.1 / 3.2.
#include "input/gesture.h"
#include "test_util.h"

using T = GestureEvent::Type;

static int drain(GestureEngine& g, GestureEvent* out, int max) {
  int n = 0;
  while (n < max && g.pop(&out[n])) ++n;
  return n;
}

static void key_without_hold_presses_and_releases_with_switch() {
  GestureEngine g;
  GestureEvent ev[4];
  g.key_event(2, true, 0);
  CHECK_EQ(drain(g, ev, 4), 1);
  CHECK(ev[0].type == T::KeyPress && ev[0].index == 2 && ev[0].slot == KeySlot::Tap);
  g.key_event(2, false, 500);
  CHECK_EQ(drain(g, ev, 4), 1);
  CHECK(ev[0].type == T::KeyRelease && ev[0].slot == KeySlot::Tap);
}

static void key_with_hold_quick_release_is_tap() {
  GestureEngine g;
  g.set_key_has_hold(0, true);
  GestureEvent ev[4];
  g.key_event(0, true, 0);
  CHECK_EQ(drain(g, ev, 4), 0);  // nothing yet: waiting to see if it is a hold
  g.key_event(0, false, 100);
  CHECK_EQ(drain(g, ev, 4), 1);
  CHECK(ev[0].type == T::KeyPress && ev[0].slot == KeySlot::Tap);
  g.tick(110);
  CHECK_EQ(drain(g, ev, 4), 0);  // pulse not over yet
  g.tick(120);
  CHECK_EQ(drain(g, ev, 4), 1);
  CHECK(ev[0].type == T::KeyRelease && ev[0].slot == KeySlot::Tap);
}

static void key_with_hold_long_press_fires_hold_once() {
  GestureEngine g;
  g.set_key_has_hold(0, true);
  GestureEvent ev[4];
  g.key_event(0, true, 0);
  g.tick(399);
  CHECK_EQ(drain(g, ev, 4), 0);
  g.tick(400);
  CHECK_EQ(drain(g, ev, 4), 1);
  CHECK(ev[0].type == T::KeyPress && ev[0].slot == KeySlot::Hold);
  g.tick(2000);
  CHECK_EQ(drain(g, ev, 4), 0);  // no repeat
  g.key_event(0, false, 2100);
  CHECK_EQ(drain(g, ev, 4), 1);
  CHECK(ev[0].type == T::KeyRelease && ev[0].slot == KeySlot::Hold);
}

static void encoder_rotation_without_button() {
  GestureEngine g;
  GestureEvent ev[4];
  g.encoder_rotate(+1, 0);
  g.encoder_rotate(-1, 10);
  CHECK_EQ(drain(g, ev, 4), 2);
  CHECK(ev[0].type == T::EncoderTrigger && ev[0].enc == EncSlot::Cw);
  CHECK(ev[1].type == T::EncoderTrigger && ev[1].enc == EncSlot::Ccw);
}

static void encoder_click_fires_on_release() {
  GestureEngine g;
  GestureEvent ev[4];
  g.encoder_button(true, 0);
  CHECK_EQ(drain(g, ev, 4), 0);
  g.encoder_button(false, 200);
  CHECK_EQ(drain(g, ev, 4), 1);
  CHECK(ev[0].type == T::EncoderTrigger && ev[0].enc == EncSlot::Click);
}

static void encoder_long_press_opens_menu_and_no_click() {
  GestureEngine g;
  GestureEvent ev[4];
  g.encoder_button(true, 0);
  g.tick(599);
  CHECK_EQ(drain(g, ev, 4), 0);
  g.tick(600);
  CHECK_EQ(drain(g, ev, 4), 1);
  CHECK(ev[0].type == T::MenuOpen);
  g.encoder_button(false, 900);
  CHECK_EQ(drain(g, ev, 4), 0);  // release after long press does nothing
}

static void press_and_rotate_opens_selector_then_confirms() {
  GestureEngine g;
  GestureEvent ev[8];
  g.encoder_button(true, 0);
  g.encoder_rotate(+1, 100);
  CHECK_EQ(drain(g, ev, 8), 2);
  CHECK(ev[0].type == T::SelectorOpen);
  CHECK(ev[1].type == T::SelectorStep && ev[1].dir == 1);
  g.encoder_rotate(-1, 200);
  CHECK_EQ(drain(g, ev, 8), 1);
  CHECK(ev[0].type == T::SelectorStep && ev[0].dir == -1);
  g.tick(5000);  // a long hold during the selector must not open the menu
  CHECK_EQ(drain(g, ev, 8), 0);
  g.encoder_button(false, 5100);
  CHECK_EQ(drain(g, ev, 8), 1);
  CHECK(ev[0].type == T::SelectorConfirm);
}

static void encoder_plus_key_is_fn_and_cancels_click() {
  GestureEngine g;
  GestureEvent ev[8];
  g.encoder_button(true, 0);
  g.key_event(4, true, 50);
  CHECK_EQ(drain(g, ev, 8), 1);
  CHECK(ev[0].type == T::KeyPress && ev[0].slot == KeySlot::Fn && ev[0].index == 4);
  g.encoder_button(false, 100);  // released first: no click
  CHECK_EQ(drain(g, ev, 8), 0);
  g.key_event(4, false, 150);    // key still releases correctly
  CHECK_EQ(drain(g, ev, 8), 1);
  CHECK(ev[0].type == T::KeyRelease && ev[0].slot == KeySlot::Fn);
}

static void rotation_in_fn_mode_is_ignored() {
  GestureEngine g;
  GestureEvent ev[8];
  g.encoder_button(true, 0);
  g.key_event(1, true, 10);
  drain(g, ev, 8);
  g.encoder_rotate(+1, 20);
  CHECK_EQ(drain(g, ev, 8), 0);
}

static void key_held_before_encoder_cancels_click() {
  GestureEngine g;
  GestureEvent ev[8];
  g.key_event(0, true, 0);
  drain(g, ev, 8);
  g.encoder_button(true, 10);
  g.encoder_button(false, 50);
  CHECK_EQ(drain(g, ev, 8), 0);
}

static void keys_ignored_while_selector_open() {
  GestureEngine g;
  GestureEvent ev[8];
  g.encoder_button(true, 0);
  g.encoder_rotate(+1, 10);
  drain(g, ev, 8);
  g.key_event(3, true, 20);
  CHECK_EQ(drain(g, ev, 8), 0);
  g.key_event(3, false, 30);
  CHECK_EQ(drain(g, ev, 8), 0);
}

static void works_across_clock_wraparound() {
  GestureEngine g;
  g.set_key_has_hold(0, true);
  GestureEvent ev[4];
  const uint32_t t0 = 0xFFFFFF00u;
  g.key_event(0, true, t0);
  g.tick(t0 + 400);  // wraps past zero
  CHECK_EQ(drain(g, ev, 4), 1);
  CHECK(ev[0].slot == KeySlot::Hold);
}

int main() {
  key_without_hold_presses_and_releases_with_switch();
  key_with_hold_quick_release_is_tap();
  key_with_hold_long_press_fires_hold_once();
  encoder_rotation_without_button();
  encoder_click_fires_on_release();
  encoder_long_press_opens_menu_and_no_click();
  press_and_rotate_opens_selector_then_confirms();
  encoder_plus_key_is_fn_and_cancels_click();
  rotation_in_fn_mode_is_ignored();
  key_held_before_encoder_cancels_click();
  keys_ignored_while_selector_open();
  works_across_clock_wraparound();
  return test_failures();
}
