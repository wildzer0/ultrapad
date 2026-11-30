/**
 * @file led_blinker.h
 * @brief "Blink N times" pattern generator for a single LED. Pure logic, no SDK.
 *
 * Used to tell the active profile without a display: N blinks = profile number N.
 *
 * WHERE TO TOUCH:
 *  - Blink speed / switch it off -> cfg::kProfileBlink* in config.h
 *  - Another indicator (e.g. an RGB LED later) -> write a new output class; the main loop
 *    only calls start() on a profile change and update() every iteration.
 *
 * Time is injected, so the class is deterministic and unit-testable.
 */
#pragma once

#include <cstdint>

class LedBlinker {
public:
    constexpr LedBlinker(uint32_t on_ms, uint32_t off_ms) : on_ms_(on_ms), off_ms_(off_ms) {}

    /** Begin a new sequence of `count` blinks (replaces any running one). 0 = just stop. */
    void start(uint8_t count, uint32_t now_ms) {
        remaining_ = count;
        phase_on_  = false;
        next_ms_   = now_ms;
        active_    = count > 0;
    }

    /**
   * Advance the pattern.
   * @param now_ms  monotonic time in milliseconds
   * @return        the level the LED must have now (true = on)
   */
    bool update(uint32_t now_ms) {
        if (!active_) return false;
        if (static_cast<int32_t>(now_ms - next_ms_) < 0) return phase_on_;
        if (phase_on_) {  // end of an "on" period
            phase_on_ = false;
            next_ms_  = now_ms + off_ms_;
            if (--remaining_ == 0) active_ = false;
        } else {  // end of an "off" period: next blink
            phase_on_ = true;
            next_ms_  = now_ms + on_ms_;
        }
        return phase_on_;
    }

    /** True while a sequence is running. */
    bool busy() const { return active_; }

private:
    uint32_t on_ms_;
    uint32_t off_ms_;
    uint32_t next_ms_   = 0;
    uint8_t  remaining_ = 0;
    bool     phase_on_  = false;
    bool     active_    = false;
};
