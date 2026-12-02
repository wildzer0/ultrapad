/**
 * @file executor.h
 * @brief Turns Actions into HID reports. Pure logic: HID output goes through HidSink.
 *
 * Pure (no SDK): on the PC the tests plug in a recording HidSink; on the device
 * hid/hid_sink.cpp sends real USB reports.
 *
 * Concepts
 *  - A *source* is whoever is holding something down: key K1..K9 (ids 0..8),
 *    an encoder pulse (id 9) or the macro runner (id 10). The keyboard report is
 *    the union of all sources, so two keys held together both stay pressed.
 *  - press()/release() drive actions that last as long as the physical key is held
 *    (keys, media, mouse click). pulse() is press + automatic release.
 *  - text and seq actions run as a non-blocking macro advanced by tick(); only
 *    one macro runs at a time (others are ignored until it finishes).
 *  - Profile switches are not done here: they are reported to ExecHost, which
 *    applies them when no macro is running (a macro reads the profile's pool).
 *
 * WHERE TO TOUCH:
 *  - new action type      -> add a case in press() and, if it is a macro step, in step()
 *  - typing speed         -> cfg::kTypeIntervalMs
 *  - host OS / layout     -> set_context() (values come from settings)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "actions/action.h"
#include "actions/layout.h"
#include "storage/profile.h"

/** Where HID reports go. Implemented by the USB layer (device) or a recorder (tests). */
class HidSink {
public:
    virtual ~HidSink() = default;
    /** Full keyboard state: modifier byte and up to 6 pressed usages (0 = empty). */
    virtual void keyboard(uint8_t mods, const uint8_t keys[6]) = 0;
    /** Consumer-control usage currently active (0 = released). */
    virtual void consumer(uint16_t usage) = 0;
    /** Mouse state: button bitmask and relative wheel / pan for this report. */
    virtual void mouse(uint8_t buttons, int8_t wheel, int8_t pan) = 0;
};

/** Receives requests the executor cannot perform itself. */
class ExecHost {
public:
    virtual ~ExecHost() = default;
    /** Switch profile. `id`/`len` are valid only for ProfileTarget::ById. */
    virtual void switch_profile(ProfileTarget target, const char* id, size_t len) = 0;
    /** Timer control (ActionType::Timer); the action carries the operation and its parameters. */
    virtual void timer_action(const Action& action) = 0;
};

class Executor {
public:
    static constexpr uint8_t kEncoderSource = 9;
    static constexpr uint8_t kMacroSource   = 10;
    static constexpr uint8_t kSourceCount   = 11;

    Executor(HidSink& hid, ExecHost& host) : hid_(hid), host_(host) {}

    /** Select the profile whose pool/steps Text and Seq actions read, plus OS and layout. */
    void set_context(const Profile* profile, hidkeys::HostOs host_os, Layout layout) {
        profile_ = profile;
        os_      = host_os;
        layout_  = layout;
    }

    /** Start an action held by `source` (key index or kEncoderSource). */
    void press(uint8_t source, const Action& action, uint32_t now_ms);
    /** End whatever `source` was holding. Safe to call when it holds nothing. */
    void release(uint8_t source);
    /** press() now and release() after kTapPulseMs (used for encoder detents). */
    void pulse(uint8_t source, const Action& action, uint32_t now_ms);

    /** Advance pulses and macros. Call every scan. */
    void tick(uint32_t now_ms);

    /** True while a macro (text/seq) runs: profile switches must wait. */
    bool busy() const { return macro_active_; }
    /** True while a macro repeats without an end of its own (toggle / while held): something must stop it. */
    bool looping() const { return macro_active_ && loop_ != SeqLoop::Once; }
    /** Abort the running macro and release what it holds. Safe when none runs. */
    void stop_macro();

    /** Release everything (e.g. USB suspended, profile deleted). */
    void release_all();

private:
    struct Src {
        bool     active                       = false;
        uint8_t  mods                         = 0;
        uint8_t  nkeys                        = 0;
        uint8_t  keys[hidkeys::kMaxComboKeys] = {};
        uint16_t consumer                     = 0;
        uint8_t  buttons                      = 0;
    };
    enum class Phase : uint8_t { Next, ReleaseStep, TextPress, TextRelease };

    void send_keyboard();
    void send_consumer();
    void send_mouse_buttons();
    void start_macro(const Action* items, uint16_t count, uint32_t now_ms, uint8_t owner = 0,
                     SeqLoop loop = SeqLoop::Once, uint16_t rounds = 1);
    void step(uint32_t now_ms);

    HidSink&        hid_;
    ExecHost&       host_;
    const Profile*  profile_ = nullptr;
    hidkeys::HostOs os_      = hidkeys::HostOs::Win;
    Layout          layout_  = Layout::Us;

    Src src_[kSourceCount];
    // Pending automatic releases for pulse().
    bool     pulse_pending_[kSourceCount] = {};
    uint32_t pulse_at_[kSourceCount]      = {};

    // Macro runner
    bool          macro_active_ = false;
    SeqLoop       loop_         = SeqLoop::Once;  ///< how the running macro repeats
    uint16_t      rounds_left_  = 0;              ///< Once: rounds still to run after the current one
    uint8_t       owner_        = 0;              ///< source that started it (pressing it again stops a Toggle loop)
    bool          pulsing_      = false;          ///< inside pulse(): a "while held" loop runs only once
    Action        solo_;                          // storage for a top-level text action
    const Action* items_    = nullptr;
    uint16_t      count_    = 0;
    uint16_t      index_    = 0;
    Phase         phase_    = Phase::Next;
    uint32_t      next_at_  = 0;
    uint16_t      text_pos_ = 0;
    uint16_t      text_end_ = 0;
    const char*   text_     = nullptr;
};
