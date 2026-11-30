// Unit tests for Debouncer (firmware/src/input/debounce.h).
#include "input/debounce.h"
#include "test_util.h"

static void accepts_after_stable_time() {
    Debouncer debouncer(5);
    CHECK(!debouncer.update(true, 0));   // just changed: not accepted yet
    CHECK(!debouncer.update(true, 4));   // 4 ms: still waiting
    CHECK(debouncer.update(true, 5));    // 5 ms: accepted
    CHECK(debouncer.update(true, 100));  // stays accepted
}

static void bounce_restarts_timer() {
    Debouncer debouncer(5);
    debouncer.update(true, 0);
    debouncer.update(false, 3);         // bounce back to low: restart
    debouncer.update(true, 4);          // up again: timer restarts at 4
    CHECK(!debouncer.update(true, 8));  // only 4 ms since restart
    CHECK(debouncer.update(true, 9));   // 5 ms since restart
}

static void release_is_debounced_too() {
    Debouncer debouncer(5);
    debouncer.update(true, 0);
    CHECK(debouncer.update(true, 5));
    CHECK(debouncer.update(false, 10));   // release starts
    CHECK(debouncer.update(false, 14));   // still reported pressed
    CHECK(!debouncer.update(false, 15));  // released
}

static void survives_clock_wraparound() {
    Debouncer      debouncer(5);
    const uint32_t start_ms = 0xFFFFFFFEu;
    debouncer.update(true, start_ms);
    CHECK(!debouncer.update(true, start_ms + 3));  // wraps past 0
    CHECK(debouncer.update(true, start_ms + 5));
}

int main() {
    accepts_after_stable_time();
    bounce_restarts_timer();
    release_is_debounced_too();
    survives_clock_wraparound();
    return test_failures();
}
