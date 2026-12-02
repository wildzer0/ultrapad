/**
 * @file timer.h
 * @brief Countdown timer and pomodoro: a small state machine driven by the millisecond clock.
 *
 * Pure logic, no SDK, no allocation, unit-tested on the PC (test/test_timer.cpp). App owns one Timer,
 * calls tick() every scan, forwards the `timer` actions of the profiles and the Timer screen to it, and
 * shows its state on Home (ring + time) and on the Timer screen. The time base is the pad's own clock,
 * so a timer keeps running while the PC is locked or asleep.
 *
 * Presets (what the knob selects on the Timer screen): pomodoro first, then plain countdowns.
 * Pomodoro: Work -> Break -> Work -> ... and a long break after cfg::kPomodoroCycles work phases; it keeps
 * running until reset. A countdown ends in Finished (the display shows "Time!") until acknowledged.
 *
 * WHERE TO TOUCH: built-in presets -> kBuiltinPresetsS; the user's own ones come from the settings (set_custom);
 * pomodoro lengths -> config.h (cfg::kPomodoro*).
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "config.h"

/** "m:ss", or "h:mm:ss" from one hour up. */
inline void format_clock(uint32_t seconds, char* out, size_t cap) {
    if (seconds >= 3600u)
        std::snprintf(out, cap, "%u:%02u:%02u", static_cast<unsigned>(seconds / 3600u),
                      static_cast<unsigned>(seconds / 60u % 60u), static_cast<unsigned>(seconds % 60u));
    else
        std::snprintf(out, cap, "%u:%02u", static_cast<unsigned>(seconds / 60u), static_cast<unsigned>(seconds % 60u));
}

class Timer {
public:
    enum class State : uint8_t { Idle, Running, Paused, Finished };
    enum class Phase : uint8_t { Countdown, Work, Break, LongBreak };
    enum class Op : uint8_t { Toggle = 0, Start = 1, Pause = 2, Reset = 3 };
    /** What a tick() changed that the user should notice. */
    enum class Event : uint8_t { None, PhaseChanged, Finished };

    /** Built-in countdowns of the knob list (seconds); the list also starts with the pomodoro and holds the user's own. */
    static constexpr uint32_t kBuiltinPresetsS[] = {60, 120, 180, 300, 600, 900, 1200, 1500, 1800, 2700, 3600, 5400};
    static constexpr uint8_t  kBuiltinCount      = sizeof(kBuiltinPresetsS) / sizeof(kBuiltinPresetsS[0]);
    static constexpr uint8_t  kMaxCustom         = 6;  ///< user timers (Settings::timer_presets)
    static constexpr uint32_t kMinCustomS        = 5;  ///< shortest countdown a user can ask for
    static constexpr uint8_t  kMaxPresets        = 1 + kBuiltinCount + kMaxCustom;

    Timer() { rebuild(); }

    State state() const { return state_; }
    Phase phase() const { return phase_; }
    bool  active() const { return state_ != State::Idle; }
    bool  pomodoro() const { return phase_ != Phase::Countdown; }
    /** The knob list: index 0 is the pomodoro, then every countdown (built-in and the user's) from short to long. */
    uint8_t preset() const { return preset_; }
    uint8_t preset_count() const { return preset_count_; }
    /** Seconds of preset `index`; 0 for the pomodoro. */
    uint32_t preset_seconds(uint8_t index) const { return index < preset_count_ ? presets_[index] : 0; }
    uint32_t selected_seconds() const { return presets_[preset_]; }
    uint8_t  cycle() const { return cycle_; }  ///< completed work phases in the current pomodoro round (0..3)
    uint32_t total_s() const { return total_s_; }

    /** Seconds left, rounded up so that the display shows 0:01 until the very end. 0 when idle. */
    uint32_t remaining_s(uint32_t now_ms) const {
        if (state_ == State::Idle || state_ == State::Finished) return 0;
        const uint32_t millis = state_ == State::Running ? left_ms(now_ms) : paused_left_ms_;
        return (millis + 999u) / 1000u;
    }

    /** 0..1000: how much of the current phase is left (for the ring). */
    uint16_t fraction_left(uint32_t now_ms) const {
        if (state_ == State::Idle || total_s_ == 0) return 0;
        if (state_ == State::Finished) return 0;
        const uint32_t millis = state_ == State::Running ? left_ms(now_ms) : paused_left_ms_;
        return static_cast<uint16_t>(static_cast<uint64_t>(millis) * 1000u / (static_cast<uint64_t>(total_s_) * 1000u));
    }

    /** Knob on the Timer screen (only while idle): move through the presets, wrapping around. */
    void step_preset(int dir) {
        if (state_ != State::Idle) return;
        preset_ = static_cast<uint8_t>((preset_ + preset_count_ + (dir > 0 ? 1 : preset_count_ - 1)) % preset_count_);
    }

    /**
     * Run an operation. `pomodoro_request` forces a pomodoro, `seconds` > 0 forces a countdown of that length
     * (clamped to cfg::kTimerMaxS); with neither, Start/Toggle uses the selected preset. Start on a paused
     * timer without explicit parameters resumes it; with parameters it restarts.
     */
    void apply(Op op, bool pomodoro_request, uint32_t seconds, uint32_t now_ms) {
        const bool explicit_request = pomodoro_request || seconds > 0;
        switch (op) {
            case Op::Reset: reset(); return;
            case Op::Pause: pause(now_ms); return;
            case Op::Toggle:
                if (state_ == State::Running) {
                    pause(now_ms);
                    return;
                }
                if (state_ == State::Paused && !explicit_request) {
                    resume(now_ms);
                    return;
                }
                begin(pomodoro_request, seconds, now_ms);
                return;
            case Op::Start:
                if (state_ == State::Paused && !explicit_request) {
                    resume(now_ms);
                    return;
                }
                begin(pomodoro_request, seconds, now_ms);
                return;
        }
    }

    void reset() {
        state_   = State::Idle;
        phase_   = Phase::Countdown;
        cycle_   = 0;
        total_s_ = 0;
    }

    /** Dismiss a finished countdown (any input does this). Returns true if there was one. */
    bool acknowledge() {
        if (state_ != State::Finished) return false;
        reset();
        return true;
    }

    /** Advance the clock. */
    Event tick(uint32_t now_ms) {
        if (state_ == State::Finished) {
            if (static_cast<int32_t>(now_ms - finished_at_ms_) >=
                static_cast<int32_t>(cfg::kTimerFinishedHoldS * 1000u))
                reset();
            return Event::None;
        }
        if (state_ != State::Running || left_ms(now_ms) > 0) return Event::None;
        if (phase_ == Phase::Countdown) {
            state_          = State::Finished;
            finished_at_ms_ = now_ms;
            return Event::Finished;
        }
        next_phase(now_ms);
        return Event::PhaseChanged;
    }

    /**
     * The user's own countdowns (seconds, up to kMaxCustom; values below kMinCustomS or above cfg::kTimerMaxS are
     * ignored). They join the knob list in order of length. The selected entry stays selected if it still exists.
     */
    void set_custom(const uint32_t* seconds, uint8_t count) {
        const uint32_t selected = presets_[preset_];
        custom_count_           = 0;
        for (uint8_t index = 0; index < count && custom_count_ < kMaxCustom; ++index) {
            if (seconds[index] >= kMinCustomS && seconds[index] <= cfg::kTimerMaxS)
                custom_[custom_count_++] = seconds[index];
        }
        rebuild();
        preset_ = 0;
        for (uint8_t index = 0; index < preset_count_; ++index)
            if (presets_[index] == selected) preset_ = index;
    }

private:
    // pomodoro (0) first, then built-in and custom countdowns sorted ascending, without duplicates
    void rebuild() {
        uint32_t all[kBuiltinCount + kMaxCustom];
        uint8_t  total = 0;
        for (uint8_t index = 0; index < kBuiltinCount; ++index)
            all[total++] = kBuiltinPresetsS[index];
        for (uint8_t index = 0; index < custom_count_; ++index)
            all[total++] = custom_[index];
        for (uint8_t outer = 1; outer < total; ++outer) {  // insertion sort
            const uint32_t value = all[outer];
            uint8_t        inner = outer;
            while (inner > 0 && all[inner - 1] > value) {
                all[inner] = all[inner - 1];
                --inner;
            }
            all[inner] = value;
        }
        preset_count_             = 0;
        presets_[preset_count_++] = 0;
        for (uint8_t index = 0; index < total; ++index)
            if (index == 0 || all[index] != all[index - 1]) presets_[preset_count_++] = all[index];
    }

    int32_t left_ms(uint32_t now_ms) const {
        const int32_t left = static_cast<int32_t>(end_ms_ - now_ms);
        return left > 0 ? left : 0;
    }

    void pause(uint32_t now_ms) {
        if (state_ != State::Running) return;
        paused_left_ms_ = static_cast<uint32_t>(left_ms(now_ms));
        state_          = State::Paused;
    }

    void resume(uint32_t now_ms) {
        if (state_ != State::Paused) return;
        end_ms_ = now_ms + paused_left_ms_;
        state_  = State::Running;
    }

    void start_phase(Phase phase, uint32_t seconds, uint32_t now_ms) {
        phase_   = phase;
        total_s_ = seconds;
        end_ms_  = now_ms + seconds * 1000u;
        state_   = State::Running;
    }

    void begin(bool pomodoro_request, uint32_t seconds, uint32_t now_ms) {
        if (!pomodoro_request && seconds == 0 && presets_[preset_] != 0) seconds = presets_[preset_];
        if (seconds > cfg::kTimerMaxS) seconds = cfg::kTimerMaxS;
        cycle_ = 0;
        if (seconds > 0)
            start_phase(Phase::Countdown, seconds, now_ms);
        else
            start_phase(Phase::Work, cfg::kPomodoroWorkS, now_ms);
    }

    // Continue from the instant the phase was due, so the long-term pace has no drift.
    void next_phase(uint32_t now_ms) {
        const uint32_t due = end_ms_;
        (void)now_ms;
        if (phase_ == Phase::Work) {
            ++cycle_;
            if (cycle_ >= cfg::kPomodoroCycles) {
                cycle_ = 0;
                start_phase(Phase::LongBreak, cfg::kPomodoroLongS, due);
            } else {
                start_phase(Phase::Break, cfg::kPomodoroBreakS, due);
            }
        } else {
            start_phase(Phase::Work, cfg::kPomodoroWorkS, due);
        }
    }

    State    state_                = State::Idle;
    Phase    phase_                = Phase::Countdown;
    uint8_t  preset_               = 0;
    uint8_t  preset_count_         = 0;
    uint32_t presets_[kMaxPresets] = {};
    uint32_t custom_[kMaxCustom]   = {};
    uint8_t  custom_count_         = 0;
    uint8_t  cycle_                = 0;
    uint32_t total_s_              = 0;
    uint32_t end_ms_               = 0;
    uint32_t paused_left_ms_       = 0;
    uint32_t finished_at_ms_       = 0;
};
