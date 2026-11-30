// Unit tests for GestureEngine: every rule of SPEC.md 3.1 / 3.2.
#include "input/gesture.h"
#include "test_util.h"

using T = GestureEvent::Type;

static int drain(GestureEngine& engine, GestureEvent* out, int max) {
    int count = 0;
    while (count < max && engine.pop(&out[count]))
        ++count;
    return count;
}

static void key_without_hold_presses_and_releases_with_switch() {
    GestureEngine engine;
    GestureEvent  events[4];
    engine.key_event(2, true, 0);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyPress && events[0].index == 2 && events[0].slot == KeySlot::Tap);
    engine.key_event(2, false, 500);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyRelease && events[0].slot == KeySlot::Tap);
}

static void key_with_hold_quick_release_is_tap() {
    GestureEngine engine;
    engine.set_key_has_hold(0, true);
    GestureEvent events[4];
    engine.key_event(0, true, 0);
    CHECK_EQ(drain(engine, events, 4), 0);  // nothing yet: waiting to see if it is a hold
    engine.key_event(0, false, 100);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyPress && events[0].slot == KeySlot::Tap);
    engine.tick(110);
    CHECK_EQ(drain(engine, events, 4), 0);  // pulse not over yet
    engine.tick(120);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyRelease && events[0].slot == KeySlot::Tap);
}

static void key_with_hold_long_press_fires_hold_once() {
    GestureEngine engine;
    engine.set_key_has_hold(0, true);
    GestureEvent events[4];
    engine.key_event(0, true, 0);
    engine.tick(399);
    CHECK_EQ(drain(engine, events, 4), 0);
    engine.tick(400);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyPress && events[0].slot == KeySlot::Hold);
    engine.tick(2000);
    CHECK_EQ(drain(engine, events, 4), 0);  // no repeat
    engine.key_event(0, false, 2100);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyRelease && events[0].slot == KeySlot::Hold);
}

static void encoder_rotation_without_button() {
    GestureEngine engine;
    GestureEvent  events[4];
    engine.encoder_rotate(+1, 0);
    engine.encoder_rotate(-1, 10);
    CHECK_EQ(drain(engine, events, 4), 2);
    CHECK(events[0].type == T::EncoderTrigger && events[0].enc == EncSlot::Cw);
    CHECK(events[1].type == T::EncoderTrigger && events[1].enc == EncSlot::Ccw);
}

static void encoder_click_fires_on_release() {
    GestureEngine engine;
    GestureEvent  events[4];
    engine.encoder_button(true, 0);
    CHECK_EQ(drain(engine, events, 4), 0);
    engine.encoder_button(false, 200);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::EncoderTrigger && events[0].enc == EncSlot::Click);
}

static void encoder_long_press_opens_menu_and_no_click() {
    GestureEngine engine;
    GestureEvent  events[4];
    engine.encoder_button(true, 0);
    engine.tick(599);
    CHECK_EQ(drain(engine, events, 4), 0);
    engine.tick(600);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::MenuOpen);
    engine.encoder_button(false, 900);
    CHECK_EQ(drain(engine, events, 4), 0);  // release after long press does nothing
}

static void press_and_rotate_opens_selector_then_confirms() {
    GestureEngine engine;
    GestureEvent  events[8];
    engine.encoder_button(true, 0);
    engine.encoder_rotate(+1, 100);
    CHECK_EQ(drain(engine, events, 8), 2);
    CHECK(events[0].type == T::SelectorOpen);
    CHECK(events[1].type == T::SelectorStep && events[1].dir == 1);
    engine.encoder_rotate(-1, 200);
    CHECK_EQ(drain(engine, events, 8), 1);
    CHECK(events[0].type == T::SelectorStep && events[0].dir == -1);
    engine.tick(5000);  // a long hold during the selector must not open the menu
    CHECK_EQ(drain(engine, events, 8), 0);
    engine.encoder_button(false, 5100);
    CHECK_EQ(drain(engine, events, 8), 1);
    CHECK(events[0].type == T::SelectorConfirm);
}

static void encoder_plus_key_is_fn_and_cancels_click() {
    GestureEngine engine;
    GestureEvent  events[8];
    engine.encoder_button(true, 0);
    engine.key_event(4, true, 50);
    CHECK_EQ(drain(engine, events, 8), 1);
    CHECK(events[0].type == T::KeyPress && events[0].slot == KeySlot::Fn && events[0].index == 4);
    engine.encoder_button(false, 100);  // released first: no click
    CHECK_EQ(drain(engine, events, 8), 0);
    engine.key_event(4, false, 150);  // key still releases correctly
    CHECK_EQ(drain(engine, events, 8), 1);
    CHECK(events[0].type == T::KeyRelease && events[0].slot == KeySlot::Fn);
}

static void rotation_in_fn_mode_is_ignored() {
    GestureEngine engine;
    GestureEvent  events[8];
    engine.encoder_button(true, 0);
    engine.key_event(1, true, 10);
    drain(engine, events, 8);
    engine.encoder_rotate(+1, 20);
    CHECK_EQ(drain(engine, events, 8), 0);
}

static void key_held_before_encoder_cancels_click() {
    GestureEngine engine;
    GestureEvent  events[8];
    engine.key_event(0, true, 0);
    drain(engine, events, 8);
    engine.encoder_button(true, 10);
    engine.encoder_button(false, 50);
    CHECK_EQ(drain(engine, events, 8), 0);
}

static void keys_ignored_while_selector_open() {
    GestureEngine engine;
    GestureEvent  events[8];
    engine.encoder_button(true, 0);
    engine.encoder_rotate(+1, 10);
    drain(engine, events, 8);
    engine.key_event(3, true, 20);
    CHECK_EQ(drain(engine, events, 8), 0);
    engine.key_event(3, false, 30);
    CHECK_EQ(drain(engine, events, 8), 0);
}

static void works_across_clock_wraparound() {
    GestureEngine engine;
    engine.set_key_has_hold(0, true);
    GestureEvent   events[4];
    const uint32_t start_ms = 0xFFFFFF00u;
    engine.key_event(0, true, start_ms);
    engine.tick(start_ms + 400);  // wraps past zero
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].slot == KeySlot::Hold);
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
