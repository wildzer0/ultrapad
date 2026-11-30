// Unit tests for EncoderDecoder (firmware/src/input/encoder_decoder.h).
#include "input/encoder_decoder.h"
#include "test_util.h"

struct Ab {
    bool level_a, level_b;
};

// One full "positive" detent from rest (A=1,B=1): AB = 11 -> 10 -> 00 -> 01 -> 11.
// Whether that is clockwise on the real knob depends on wiring: see cfg::kEncoderInvert.
static const Ab kCw[]  = {{true, false}, {false, false}, {false, true}, {true, true}};
static const Ab kCcw[] = {{false, true}, {false, false}, {true, false}, {true, true}};

static int feed(EncoderDecoder& decoder, const Ab* seq, int count) {
    int total = 0;
    for (int step_index = 0; step_index < count; ++step_index)
        total += decoder.update(seq[step_index].level_a, seq[step_index].level_b);
    return total;
}

static void one_detent_each_way() {
    EncoderDecoder decoder(4);
    CHECK_EQ(feed(decoder, kCw, 4), 1);
    CHECK_EQ(feed(decoder, kCcw, 4), -1);
}

static void several_detents() {
    EncoderDecoder decoder(4);
    int            total = 0;
    for (int cycle = 0; cycle < 5; ++cycle)
        total += feed(decoder, kCw, 4);
    CHECK_EQ(total, 5);
}

static void partial_turn_and_back_gives_nothing() {
    EncoderDecoder decoder(4);
    CHECK_EQ(decoder.update(true, false), 0);   // 11 -> 10
    CHECK_EQ(decoder.update(false, false), 0);  // 10 -> 00
    CHECK_EQ(decoder.update(true, false), 0);   // back 00 -> 10
    CHECK_EQ(decoder.update(true, true), 0);    // back at rest
    // Remainder must be cleared: a full detent still yields exactly one event.
    CHECK_EQ(feed(decoder, kCw, 4), 1);
}

static void invalid_jump_is_ignored() {
    EncoderDecoder decoder(4);
    CHECK_EQ(decoder.update(false, false), 0);  // 11 -> 00: skipped a state
}

static void invert_flips_direction() {
    EncoderDecoder decoder(4, true);
    CHECK_EQ(feed(decoder, kCw, 4), -1);
}

static void two_steps_per_detent() {
    EncoderDecoder decoder(2);
    CHECK_EQ(feed(decoder, kCw, 4), 2);  // 4 transitions = 2 detents
}

int main() {
    one_detent_each_way();
    several_detents();
    partial_turn_and_back_gives_nothing();
    invalid_jump_is_ignored();
    invert_flips_direction();
    two_steps_per_detent();
    return test_failures();
}
