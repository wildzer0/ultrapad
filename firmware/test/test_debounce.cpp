// Unit tests for Debouncer (firmware/src/input/debounce.h).
#include "input/debounce.h"
#include "test_util.h"

static void accepts_after_stable_time() {
  Debouncer d(5);
  CHECK(!d.update(true, 0));   // just changed: not accepted yet
  CHECK(!d.update(true, 4));   // 4 ms: still waiting
  CHECK(d.update(true, 5));    // 5 ms: accepted
  CHECK(d.update(true, 100));  // stays accepted
}

static void bounce_restarts_timer() {
  Debouncer d(5);
  d.update(true, 0);
  d.update(false, 3);          // bounce back to low: restart
  d.update(true, 4);           // up again: timer restarts at 4
  CHECK(!d.update(true, 8));   // only 4 ms since restart
  CHECK(d.update(true, 9));    // 5 ms since restart
}

static void release_is_debounced_too() {
  Debouncer d(5);
  d.update(true, 0);
  CHECK(d.update(true, 5));
  CHECK(d.update(false, 10));  // release starts
  CHECK(d.update(false, 14));  // still reported pressed
  CHECK(!d.update(false, 15)); // released
}

static void survives_clock_wraparound() {
  Debouncer d(5);
  const uint32_t t0 = 0xFFFFFFFEu;
  d.update(true, t0);
  CHECK(!d.update(true, t0 + 3));  // wraps past 0
  CHECK(d.update(true, t0 + 5));
}

int main() {
  accepts_after_stable_time();
  bounce_restarts_timer();
  release_is_debounced_too();
  survives_clock_wraparound();
  return test_failures();
}
