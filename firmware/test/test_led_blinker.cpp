// Tests for the blink pattern generator (output/led_blinker.h).
#include "output/led_blinker.h"

#include "test_util.h"

// Run the blinker 1 ms at a time and count the rising edges and the total time it is busy.
static void run(LedBlinker& b, uint32_t t0, uint32_t span, int* edges, uint32_t* busy_until) {
  bool prev = false;
  *edges = 0;
  *busy_until = 0;
  for (uint32_t i = 0; i < span; ++i) {  // i counted separately: t0 + i may wrap
    const uint32_t t = t0 + i;
    const bool on = b.update(t);
    if (on && !prev) ++*edges;
    prev = on;
    if (b.busy() || on) *busy_until = t - t0;
  }
}

static void test_counts_blinks() {
  for (uint8_t n = 1; n <= 5; ++n) {
    LedBlinker b(100, 150);
    b.start(n, 1000);
    int edges;
    uint32_t until;
    run(b, 1000, 3000, &edges, &until);
    CHECK_EQ(edges, static_cast<int>(n));
    CHECK(!b.busy());
    CHECK(!b.update(5000));  // LED off when done
  }
}

static void test_idle_and_zero() {
  LedBlinker b(100, 150);
  CHECK(!b.update(0));
  b.start(0, 10);
  CHECK(!b.busy());
  CHECK(!b.update(20));
}

static void test_restart_replaces_sequence() {
  LedBlinker b(100, 150);
  b.start(5, 0);
  for (uint32_t t = 0; t < 300; ++t) b.update(t);  // partway through
  b.start(2, 300);
  int edges;
  uint32_t until;
  run(b, 300, 2000, &edges, &until);
  CHECK_EQ(edges, 2);
}

static void test_clock_wraparound() {
  LedBlinker b(100, 150);
  const uint32_t t0 = 0xFFFFFF00u;  // 256 ms before the 32-bit wrap
  b.start(3, t0);
  int edges;
  uint32_t until;
  run(b, t0, 2000, &edges, &until);
  CHECK_EQ(edges, 3);
}

int main() {
  test_counts_blinks();
  test_idle_and_zero();
  test_restart_replaces_sequence();
  test_clock_wraparound();
  return test_failures();
}
