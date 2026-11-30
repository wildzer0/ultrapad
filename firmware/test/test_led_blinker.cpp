// Tests for the blink pattern generator (output/led_blinker.h).
#include "output/led_blinker.h"

#include "test_util.h"

// Run the blinker 1 ms at a time and count the rising edges and the total time it is busy.
static void run(LedBlinker& blinker, uint32_t start_ms, uint32_t span, int* edges, uint32_t* busy_until) {
    bool prev   = false;
    *edges      = 0;
    *busy_until = 0;
    for (uint32_t offset = 0; offset < span; ++offset) {  // i counted separately: t0 + i may wrap
        const uint32_t now_ms = start_ms + offset;
        const bool     is_on  = blinker.update(now_ms);
        if (is_on && !prev) ++*edges;
        prev = is_on;
        if (blinker.busy() || is_on) *busy_until = now_ms - start_ms;
    }
}

static void test_counts_blinks() {
    for (uint8_t blink_count = 1; blink_count <= 5; ++blink_count) {
        LedBlinker blinker(100, 150);
        blinker.start(blink_count, 1000);
        int      edges;
        uint32_t until;
        run(blinker, 1000, 3000, &edges, &until);
        CHECK_EQ(edges, static_cast<int>(blink_count));
        CHECK(!blinker.busy());
        CHECK(!blinker.update(5000));  // LED off when done
    }
}

static void test_idle_and_zero() {
    LedBlinker blinker(100, 150);
    CHECK(!blinker.update(0));
    blinker.start(0, 10);
    CHECK(!blinker.busy());
    CHECK(!blinker.update(20));
}

static void test_restart_replaces_sequence() {
    LedBlinker blinker(100, 150);
    blinker.start(5, 0);
    for (uint32_t now_ms = 0; now_ms < 300; ++now_ms)
        blinker.update(now_ms);  // partway through
    blinker.start(2, 300);
    int      edges;
    uint32_t until;
    run(blinker, 300, 2000, &edges, &until);
    CHECK_EQ(edges, 2);
}

static void test_clock_wraparound() {
    LedBlinker     blinker(100, 150);
    const uint32_t start_ms = 0xFFFFFF00u;  // 256 ms before the 32-bit wrap
    blinker.start(3, start_ms);
    int      edges;
    uint32_t until;
    run(blinker, start_ms, 2000, &edges, &until);
    CHECK_EQ(edges, 3);
}

int main() {
    test_counts_blinks();
    test_idle_and_zero();
    test_restart_replaces_sequence();
    test_clock_wraparound();
    return test_failures();
}
