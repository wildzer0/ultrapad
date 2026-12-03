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

// With set_long_press_opens_menu(false) (the map used as Home) a long hold only stays held: no menu, the layer can be
// looked at; a key is still Fn, rotation still opens the selector, and the release does nothing (no click).
static void long_hold_without_menu_stays_held_for_fn() {
    GestureEngine engine;
    engine.set_long_press_opens_menu(false);
    GestureEvent events[8];
    engine.encoder_button(true, 0);
    engine.tick(5000);                      // far past the long press
    CHECK_EQ(drain(engine, events, 8), 0);  // no MenuOpen
    engine.key_event(3, true, 5100);
    CHECK_EQ(drain(engine, events, 8), 1);
    CHECK(events[0].type == T::KeyPress && events[0].slot == KeySlot::Fn && events[0].index == 3);
    engine.key_event(3, false, 5200);
    drain(engine, events, 8);
    engine.encoder_button(false, 5300);
    CHECK_EQ(drain(engine, events, 8), 0);  // no click after the Fn key
}

static void long_hold_without_menu_release_does_nothing_and_rotation_opens_selector() {
    GestureEngine engine;
    engine.set_long_press_opens_menu(false);
    GestureEvent events[8];
    engine.encoder_button(true, 0);
    engine.tick(2000);
    engine.encoder_button(false, 2100);
    CHECK_EQ(drain(engine, events, 8), 0);  // not a click: it was a long hold

    engine.encoder_button(true, 3000);
    engine.tick(4000);  // held long, no key
    engine.encoder_rotate(+1, 4100);
    CHECK_EQ(drain(engine, events, 8), 2);
    CHECK(events[0].type == T::SelectorOpen && events[1].type == T::SelectorStep);
    engine.encoder_button(false, 4200);
    CHECK_EQ(drain(engine, events, 8), 1);
    CHECK(events[0].type == T::SelectorConfirm);

    engine.encoder_button(true, 5000);  // a quick click is still a click
    engine.encoder_button(false, 5100);
    CHECK_EQ(drain(engine, events, 8), 1);
    CHECK(events[0].type == T::EncoderTrigger && events[0].enc == EncSlot::Click);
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

// ---- double / triple tap -------------------------------------------------------------------------------------

static void single_tap_waits_for_a_second_tap() {
    GestureEngine engine;
    engine.set_key_taps(0, 2);
    GestureEvent events[4];
    engine.key_event(0, true, 0);
    engine.key_event(0, false, 50);
    CHECK_EQ(drain(engine, events, 4), 0);  // not yet: a second tap may follow
    engine.tick(50 + cfg::kTapMs - 1);
    CHECK_EQ(drain(engine, events, 4), 0);
    engine.tick(50 + cfg::kTapMs);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyPress && events[0].slot == KeySlot::Tap);
    engine.tick(50 + cfg::kTapMs + cfg::kTapPulseMs);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyRelease && events[0].slot == KeySlot::Tap);
}

static void double_tap_fires_at_the_second_release() {
    GestureEngine engine;
    engine.set_key_taps(3, 2);
    GestureEvent events[4];
    engine.key_event(3, true, 0);
    engine.key_event(3, false, 40);
    engine.key_event(3, true, 120);  // within tap_ms
    CHECK_EQ(drain(engine, events, 4), 0);
    engine.key_event(3, false, 160);
    CHECK_EQ(drain(engine, events, 4), 1);  // maximum reached: no further waiting
    CHECK(events[0].type == T::KeyPress && events[0].slot == KeySlot::Tap2 && events[0].index == 3);
    engine.tick(160 + cfg::kTapPulseMs);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyRelease && events[0].slot == KeySlot::Tap2);
}

static void triple_tap_and_the_two_tap_result_of_a_triple_key() {
    GestureEngine engine;
    engine.set_key_taps(1, 3);
    GestureEvent events[4];
    for (int tap = 0; tap < 3; ++tap) {
        engine.key_event(1, true, tap * 100);
        engine.key_event(1, false, tap * 100 + 30);
    }
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].slot == KeySlot::Tap3);
    engine.tick(1000);
    drain(engine, events, 4);

    engine.key_event(1, true, 2000);
    engine.key_event(1, false, 2030);
    engine.key_event(1, true, 2100);
    engine.key_event(1, false, 2130);
    CHECK_EQ(drain(engine, events, 4), 0);  // a third tap could still come
    engine.tick(2130 + cfg::kTapMs);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].slot == KeySlot::Tap2);
}

static void taps_too_far_apart_are_separate_single_taps() {
    GestureEngine engine;
    engine.set_key_taps(0, 2);
    GestureEvent events[4];
    engine.key_event(0, true, 0);
    engine.key_event(0, false, 30);
    engine.key_event(0, true, 30 + cfg::kTapMs + 50);  // the wait ended first: tap fired, then a new press
    CHECK(drain(engine, events, 4) >= 1);
    CHECK(events[0].slot == KeySlot::Tap);
}

static void key_with_hold_and_taps_keeps_both() {
    GestureEngine engine;
    engine.set_key_has_hold(0, true);
    engine.set_key_taps(0, 2);
    GestureEvent events[4];
    engine.key_event(0, true, 0);
    engine.tick(cfg::kKeyHoldMs);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].slot == KeySlot::Hold);  // held: the hold, as always
    engine.key_event(0, false, 600);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].type == T::KeyRelease && events[0].slot == KeySlot::Hold);

    engine.key_event(0, true, 1000);  // quick tap, quick tap: double
    engine.key_event(0, false, 1050);
    engine.key_event(0, true, 1100);
    engine.key_event(0, false, 1150);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].slot == KeySlot::Tap2);
}

static void multi_tap_key_has_no_held_tap() {
    GestureEngine engine;
    engine.set_key_taps(0, 2);
    GestureEvent events[4];
    engine.key_event(0, true, 0);
    CHECK_EQ(drain(engine, events, 4), 0);  // nothing while it is down
    engine.key_event(0, false, 2000);       // even a long press counts as one tap
    engine.tick(2000 + cfg::kTapMs);
    CHECK_EQ(drain(engine, events, 4), 1);
    CHECK(events[0].slot == KeySlot::Tap);
}

// ---- combos --------------------------------------------------------------------------------------------------

static void two_keys_within_the_window_make_a_combo() {
    GestureEngine engine;
    engine.set_combo(0, 0, 1);
    GestureEvent events[6];
    engine.key_event(0, true, 0);
    CHECK_EQ(drain(engine, events, 6), 0);  // waiting for the partner
    engine.key_event(1, true, 20);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::ComboPress && events[0].index == 0);
    engine.key_event(1, false, 300);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::ComboRelease && events[0].index == 0);
    engine.key_event(0, false, 320);  // the other key going up does nothing
    CHECK_EQ(drain(engine, events, 6), 0);
    engine.key_event(0, true, 1000);  // and both work again afterwards
    engine.tick(1000 + cfg::kComboMs);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::KeyPress && events[0].index == 0);
}

static void a_lone_key_of_a_combo_acts_after_the_window() {
    GestureEngine engine;
    engine.set_combo(0, 0, 1);
    GestureEvent events[6];
    engine.key_event(0, true, 0);
    engine.tick(cfg::kComboMs - 1);
    CHECK_EQ(drain(engine, events, 6), 0);
    engine.tick(cfg::kComboMs);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::KeyPress && events[0].index == 0 && events[0].slot == KeySlot::Tap);
    engine.key_event(0, false, 500);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::KeyRelease);
    // the partner pressed much later is no combo
    engine.key_event(0, true, 1000);
    engine.tick(1000 + cfg::kComboMs);
    drain(engine, events, 6);
    engine.key_event(1, true, 1200);
    engine.tick(1200 + cfg::kComboMs);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::KeyPress && events[0].index == 1);
}

static void quick_release_of_a_combo_key_is_still_a_tap() {
    GestureEngine engine;
    engine.set_combo(0, 0, 1);
    GestureEvent events[6];
    engine.key_event(0, true, 0);
    engine.key_event(0, false, 10);  // released inside the window, no partner
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::KeyPress && events[0].slot == KeySlot::Tap);
    engine.tick(10 + cfg::kTapPulseMs);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::KeyRelease);
}

static void keys_outside_any_combo_are_not_delayed() {
    GestureEngine engine;
    engine.set_combo(0, 0, 1);
    GestureEvent events[6];
    engine.key_event(4, true, 0);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::KeyPress && events[0].index == 4);
}

static void the_fn_layer_beats_combos() {
    GestureEngine engine;
    engine.set_combo(0, 0, 1);
    GestureEvent events[6];
    engine.encoder_button(true, 0);
    engine.key_event(0, true, 10);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::KeyPress && events[0].slot == KeySlot::Fn);
}

static void a_combo_key_with_a_hold_still_holds() {
    GestureEngine engine;
    engine.set_combo(0, 0, 1);
    engine.set_key_has_hold(0, true);
    GestureEvent events[6];
    engine.key_event(0, true, 0);
    engine.tick(cfg::kComboMs + cfg::kKeyHoldMs - 1);  // the hold counts from the real press, not from the wait's end
    CHECK_EQ(drain(engine, events, 6), 0);
    engine.tick(cfg::kKeyHoldMs);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].slot == KeySlot::Hold);
}

static void two_combos_share_a_key() {
    GestureEngine engine;
    engine.set_combo(0, 0, 1);
    engine.set_combo(1, 1, 2);
    GestureEvent events[6];
    engine.key_event(1, true, 0);
    engine.key_event(2, true, 10);
    CHECK_EQ(drain(engine, events, 6), 1);
    CHECK(events[0].type == T::ComboPress && events[0].index == 1);
}

int main() {
    key_without_hold_presses_and_releases_with_switch();
    key_with_hold_quick_release_is_tap();
    key_with_hold_long_press_fires_hold_once();
    encoder_rotation_without_button();
    encoder_click_fires_on_release();
    encoder_long_press_opens_menu_and_no_click();
    long_hold_without_menu_stays_held_for_fn();
    long_hold_without_menu_release_does_nothing_and_rotation_opens_selector();
    press_and_rotate_opens_selector_then_confirms();
    encoder_plus_key_is_fn_and_cancels_click();
    rotation_in_fn_mode_is_ignored();
    key_held_before_encoder_cancels_click();
    keys_ignored_while_selector_open();
    works_across_clock_wraparound();
    single_tap_waits_for_a_second_tap();
    double_tap_fires_at_the_second_release();
    triple_tap_and_the_two_tap_result_of_a_triple_key();
    taps_too_far_apart_are_separate_single_taps();
    key_with_hold_and_taps_keeps_both();
    multi_tap_key_has_no_held_tap();
    two_keys_within_the_window_make_a_combo();
    a_lone_key_of_a_combo_acts_after_the_window();
    quick_release_of_a_combo_key_is_still_a_tap();
    keys_outside_any_combo_are_not_delayed();
    the_fn_layer_beats_combos();
    a_combo_key_with_a_hold_still_holds();
    two_combos_share_a_key();
    return test_failures();
}
