/**
 * @file encoder_decoder.h
 * @brief Quadrature decoder for a rotary encoder. Pure logic, no SDK.
 *
 * WHERE TO TOUCH:
 *  - Wrong rotation direction  -> the "enc_invert" setting (web app), default cfg::kEncoderInvert
 *  - One click = 2 steps, not 4 -> cfg::kEncoderStepsPerDetent (config.h)
 *
 * How it works: the pair (A, B) is a 2-bit Gray code. Every valid transition
 * moves one step forward (+1) or backward (-1); an impossible jump (both bits
 * changed, i.e. a missed sample or a bounce) counts as 0. Steps are summed and
 * one event is emitted every `steps_per_detent`. At the rest position (both
 * lines high, thanks to the pull-ups) the sum is reset, so a bounce can never
 * leave a stale remainder.
 */
#pragma once

#include <cstdint>

class EncoderDecoder {
public:
    /**
   * @param steps_per_detent  transitions per mechanical click (4 for most EC11)
   * @param invert            swap the direction
   */
    explicit constexpr EncoderDecoder(int8_t steps_per_detent = 4, bool invert = false)
        : steps_per_detent_(steps_per_detent), invert_(invert), prev_(kRest), acc_(0) {}

    /**
   * Feed one sample of the two lines.
   * @param a  level of line A (true = high)
   * @param b  level of line B (true = high)
   * @return   +1 clockwise detent, -1 counter-clockwise detent, 0 nothing
   */
    int8_t update(bool level_a, bool level_b) {
        const uint8_t current_state = static_cast<uint8_t>((level_a ? 2 : 0) | (level_b ? 1 : 0));
        if (current_state == prev_) return 0;

        acc_  = static_cast<int8_t>(acc_ + kTransition[(prev_ << 2) | current_state]);
        prev_ = current_state;

        int8_t out = 0;
        if (acc_ >= steps_per_detent_) {
            out = 1;
        } else if (acc_ <= -steps_per_detent_) {
            out = -1;
        }
        if (out != 0 || current_state == kRest) acc_ = 0;  // detent done, or back at rest

        return invert_ ? static_cast<int8_t>(-out) : out;
    }

private:
    static constexpr uint8_t kRest = 3;  // A=1, B=1 with pull-ups
    // Index: (previous << 2) | current. +1 = clockwise step, -1 = counter-clockwise.
    static constexpr int8_t kTransition[16] = {0,  +1, -1, 0,   // from 00
                                               -1, 0,  0,  +1,  // from 01
                                               +1, 0,  0,  -1,  // from 10
                                               0,  -1, +1, 0};  // from 11

    int8_t  steps_per_detent_;
    bool    invert_;
    uint8_t prev_;
    int8_t  acc_;
};
