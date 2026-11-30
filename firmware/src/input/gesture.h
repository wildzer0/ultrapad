/**
 * @file gesture.h
 * @brief Gesture state machine for the 9 keys and the encoder (SPEC.md 3.1, 3.2).
 *
 * Pure logic (no SDK, no clock): the caller passes the time in milliseconds,
 * so the whole thing is unit-tested on the PC (test/test_gesture.cpp).
 *
 * Input  : debounced key edges, encoder detents, encoder button edges, tick().
 * Output : a FIFO of GestureEvent that the dispatcher turns into HID actions
 *          (or into UI navigation when a menu is open).
 *
 * WHERE TO TOUCH:
 *  - Thresholds (long press 600 ms, key hold 400 ms)  -> cfg:: in config.h
 *  - New gesture (e.g. double click)                  -> add a state in gesture.cpp and
 *    a case in test_gesture.cpp. Keep the rule "no output without a test".
 *
 * Rules implemented (SPEC.md 3.1):
 *  - encoder click fires on release (< long press), never after a rotation or key press;
 *  - encoder held + rotate  -> profile selector, confirmed on release;
 *  - encoder held >= long press (no rotation, no key) -> menu;
 *  - encoder held + key Kn  -> the key's "fn" action (stays pressed while Kn is held);
 *  - key with `hold` defined: tap on quick release, hold after kKeyHoldMs;
 *  - key without `hold`: tap fires immediately and stays pressed while the key is held.
 */
#pragma once

#include <cstdint>

#include "config.h"

/** Which action slot of a key a KeyPress/KeyRelease refers to. */
enum class KeySlot : uint8_t { Tap = 0, Hold = 1, Fn = 2 };

/** Which encoder action an EncoderTrigger refers to. */
enum class EncSlot : uint8_t { Cw = 0, Ccw = 1, Click = 2 };

struct GestureEvent {
    enum class Type : uint8_t {
        KeyPress,         ///< index = key (0..8), slot
        KeyRelease,       ///< index = key, slot
        EncoderTrigger,   ///< enc = Cw/Ccw/Click; momentary (press + release)
        MenuOpen,         ///< long press of the encoder
        SelectorOpen,     ///< encoder pressed and rotated: open the profile selector
        SelectorStep,     ///< dir = +1/-1
        SelectorConfirm,  ///< encoder released while the selector was open
    };
    Type    type  = Type::KeyPress;
    KeySlot slot  = KeySlot::Tap;
    EncSlot enc   = EncSlot::Click;
    uint8_t index = 0;
    int8_t  dir   = 0;
};

class GestureEngine {
public:
    /** Timing parameters; defaults come from config.h. */
    struct Timing {
        uint32_t long_press_ms = cfg::kEncoderLongPressMs;
        uint32_t key_hold_ms   = cfg::kKeyHoldMs;
        uint32_t tap_pulse_ms  = cfg::kTapPulseMs;
    };

    GestureEngine() = default;
    explicit GestureEngine(const Timing& timing) : timing_(timing) {}

    /** Change the timings at run time (the web app can edit them). */
    void set_timing(const Timing& timing) { timing_ = timing; }

    /** Tell the engine whether the active profile defines `hold` for key `i`. */
    void set_key_has_hold(uint8_t key_index, bool has_hold) {
        if (key_index < cfg::kKeyCount) has_hold_[key_index] = has_hold;
    }

    /** Debounced key edge. */
    void key_event(uint8_t index, bool down, uint32_t now_ms);
    /** One encoder detent: +1 clockwise, -1 counter-clockwise. */
    void encoder_rotate(int8_t dir, uint32_t now_ms);
    /** Debounced encoder button edge. */
    void encoder_button(bool down, uint32_t now_ms);
    /** Call regularly (every scan) so timeouts fire even without input. */
    void tick(uint32_t now_ms);

    /** Pop the oldest pending event. @return false when the queue is empty. */
    bool pop(GestureEvent* out);

private:
    enum class KeyState : uint8_t { Idle, PendingHold, TapHeld, HoldHeld, FnHeld, PulseTap, Ignored };
    enum class EncState : uint8_t { Idle, Pressed, Selector, FnMode, Cancelled };

    static constexpr uint8_t kQueueSize = 32;

    void push(const GestureEvent& gesture);
    bool any_key_active() const;

    Timing   timing_;
    bool     has_hold_[cfg::kKeyCount] = {};
    KeyState key_[cfg::kKeyCount]      = {};
    uint32_t key_t_[cfg::kKeyCount]    = {};  // PendingHold: press time; PulseTap: release time
    EncState enc_                      = EncState::Idle;
    uint32_t enc_t_                    = 0;

    GestureEvent queue_[kQueueSize];
    uint8_t      head_ = 0, tail_ = 0;
};
