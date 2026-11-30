/**
 * @file debounce.h
 * @brief Time-injected debouncer for one digital input. Pure logic, no SDK.
 *
 * WHERE TO TOUCH: the debounce time is cfg::kDebounceMs (config.h); this file
 * only needs to change if the filtering strategy changes.
 *
 * Strategy: the output follows the raw input only after the raw level has
 * stayed unchanged for `stable_ms`. Time is passed in by the caller, so the
 * class is deterministic and unit-testable. Uses unsigned subtraction, so it
 * is safe across the 32-bit millisecond wrap-around.
 */
#pragma once

#include <cstdint>

class Debouncer {
public:
    /**
   * @param stable_ms  how long the raw level must be steady before it is accepted
   * @param initial    initial debounced state (false = released)
   */
    explicit constexpr Debouncer(uint32_t stable_ms, bool initial = false)
        : stable_ms_(stable_ms), stable_(initial), candidate_(initial), since_ms_(0) {}

    /**
   * Feed one raw sample.
   * @param raw     true when the input is active (e.g. key pressed)
   * @param now_ms  monotonic time in milliseconds
   * @return        the debounced state
   */
    bool update(bool raw, uint32_t now_ms) {
        if (raw != candidate_) {
            candidate_ = raw;  // level changed: restart the stability timer
            since_ms_  = now_ms;
        } else if (candidate_ != stable_ && (now_ms - since_ms_) >= stable_ms_) {
            stable_ = candidate_;  // steady long enough: accept it
        }
        return stable_;
    }

    /** Last debounced state. */
    constexpr bool state() const { return stable_; }

private:
    uint32_t stable_ms_;
    bool     stable_;
    bool     candidate_;
    uint32_t since_ms_;
};
