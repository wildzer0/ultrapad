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
 *  - encoder held >= long press (no rotation, no key) -> menu (unless set_long_press_opens_menu(false): then it only
 *    stays held: keys are still Fn, rotation still opens the selector, and the release does nothing);
 *  - encoder held + key Kn  -> the key's "fn" action (stays pressed while Kn is held);
 *  - key with `hold` defined: tap on quick release, hold after kKeyHoldMs;
 *  - key without `hold`: tap fires immediately and stays pressed while the key is held;
 *  - key with `tap2` / `tap3` (set_key_taps): taps are counted; the action of the last tap runs as a short pulse
 *    when the count reaches the maximum or tap_ms passes without another tap (so a single tap is delayed by tap_ms);
 *  - combos (set_combo): when both keys of a pair go down within combo_ms the pair gives ONE ComboPress (held until
 *    either key goes up, then ComboRelease) and neither key does anything on its own; a key that belongs to a combo
 *    waits up to combo_ms for its partner before acting.
 */
#pragma once

#include <cstdint>

#include "config.h"

/** Which action slot of a key a KeyPress/KeyRelease refers to. */
enum class KeySlot : uint8_t { Tap = 0, Hold = 1, Fn = 2, Tap2 = 3, Tap3 = 4 };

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
        ComboPress,       ///< index = combo number (see set_combo): both keys went down within combo_ms
        ComboRelease,     ///< index = combo number: one of its keys went up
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
        uint32_t combo_ms      = cfg::kComboMs;
        uint32_t tap_ms        = cfg::kTapMs;
    };

    GestureEngine() = default;
    explicit GestureEngine(const Timing& timing) : timing_(timing) {}

    /** Change the timings at run time (the web app can edit them). */
    void set_timing(const Timing& timing) { timing_ = timing; }

    /** Change only the knob's long-press threshold (Home uses the peek time, the menus the user's setting). */
    void set_long_press_ms(uint32_t long_press_ms) { timing_.long_press_ms = long_press_ms; }

    /**
     * Whether holding the encoder long enough (no key, no rotation) gives MenuOpen. With false it only stays held, so
     * the Fn layer can be looked at as long as wanted (the map used as Home); the release then does nothing.
     */
    void set_long_press_opens_menu(bool opens_menu) { long_press_opens_menu_ = opens_menu; }

    /** Tell the engine whether the active profile defines `hold` for key `i`. */
    void set_key_has_hold(uint8_t key_index, bool has_hold) {
        if (key_index < cfg::kKeyCount) has_hold_[key_index] = has_hold;
    }

    /** How many taps key `i` understands: 1 (default), 2 or 3 (the highest of tap/tap2/tap3 defined). */
    void set_key_taps(uint8_t key_index, uint8_t max_taps) {
        if (key_index < cfg::kKeyCount) max_taps_[key_index] = max_taps < 1 ? 1 : max_taps > 3 ? 3 : max_taps;
    }
    /** Define combo number `combo` (0..kMaxCombos-1) as keys `key_a` + `key_b` (0-based). */
    void set_combo(uint8_t combo, uint8_t key_a, uint8_t key_b);
    void clear_combos() { combo_count_ = 0; }
    /** First key of a combo (the one whose executor slot the combo uses). */
    uint8_t combo_key(uint8_t combo) const { return combo < combo_count_ ? combo_a_[combo] : 0; }
    uint8_t combo_other_key(uint8_t combo) const { return combo < combo_count_ ? combo_b_[combo] : 0; }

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
    enum class KeyState : uint8_t {
        Idle,
        PendingHold,  ///< down, has a hold action: tap or hold?
        TapHeld,
        HoldHeld,
        FnHeld,
        PulseTap,  ///< a pulse was started; key_t_ = when to release it, pulse_slot_ = which one
        Ignored,
        PendingCombo,  ///< down, waiting up to combo_ms for the partner of a combo
        ComboHeld,     ///< part of a pressed combo
        MultiDown,     ///< down, counting taps (tap2/tap3)
        MultiWait      ///< up, waiting tap_ms for one more tap; key_t_ = deadline
    };
    enum class EncState : uint8_t { Idle, Pressed, LongHeld, Selector, FnMode, Cancelled };

    static constexpr uint8_t kQueueSize = 32;

public:
    static constexpr uint8_t kMaxCombos = 6;

private:
    void push(const GestureEvent& gesture);
    void begin_press(uint8_t key_index, uint32_t pressed_at_ms);
    void fire_pulse(uint8_t key_index, KeySlot slot, uint32_t now_ms);
    int  combo_with(uint8_t key_index, KeyState partner_state) const;
    bool any_key_active() const;

    Timing   timing_;
    bool     has_hold_[cfg::kKeyCount]   = {};
    uint8_t  max_taps_[cfg::kKeyCount]   = {1, 1, 1, 1, 1, 1, 1, 1, 1};
    uint8_t  tap_count_[cfg::kKeyCount]  = {};
    KeySlot  pulse_slot_[cfg::kKeyCount] = {};
    uint8_t  combo_of_[cfg::kKeyCount]   = {};  // ComboHeld: which combo
    uint8_t  combo_a_[kMaxCombos]        = {};
    uint8_t  combo_b_[kMaxCombos]        = {};
    uint8_t  combo_count_                = 0;
    KeyState key_[cfg::kKeyCount]        = {};
    uint32_t key_t_[cfg::kKeyCount]      = {};  // PendingHold: press time; PulseTap: release time
    EncState enc_                        = EncState::Idle;
    bool     long_press_opens_menu_      = true;
    uint32_t enc_t_                      = 0;

    GestureEvent queue_[kQueueSize];
    uint8_t      head_ = 0, tail_ = 0;
};
