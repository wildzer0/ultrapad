/**
 * @file app.h
 * @brief Application core running on core 0: input -> gestures -> actions / UI state.
 *
 * App ties together everything that has no hardware dependency:
 *   GestureEngine (input/), Executor (actions/), ProfileStore + Settings (storage/),
 *   Protocol (protocol/) and the UI state machine (menus, selector, test, settings).
 * The hardware layer (main.cpp, hid/, ui/) only feeds it inputs and time, forwards
 * its HID reports to USB, and renders its UiSnapshot. Unit tests drive it directly
 * (test/test_app.cpp), so the whole behaviour is verified without a board.
 *
 * Threading: every method except read_snapshot() is core 0 only.
 *
 * WHERE TO TOUCH:
 *  - a new screen         -> Screen (ui_snapshot.h), App::dispatch_* and refresh_snapshot (app.cpp),
 *                            then ui/screens.cpp for the drawing
 *  - a new setting row    -> App::settings_row_text / settings_edit (app.cpp)
 *  - behaviour of gestures-> input/gesture.cpp (not here)
 */
#pragma once

#include <atomic>
#include <cstdint>

#include "actions/executor.h"
#include "app/timer.h"
#include "app/ui_snapshot.h"
#include "input/gesture.h"
#include "protocol/events.h"
#include "protocol/protocol.h"
#include "storage/profile_store.h"
#include "storage/settings.h"
#include "storage/stats.h"

class App : public ExecHost, public ProtocolHost {
public:
    /** `icons` is the store of user icons (null: none, e.g. in tests that do not need it). */
    App(Storage& storage, HidSink& hid, icons::IconStore* icons = nullptr);

    /** Load settings and profiles, activate the saved profile. Call once at boot. */
    void init(uint32_t now_ms);

    // --- inputs (already debounced) --------------------------------------------------------
    void on_key(uint8_t index, bool down, uint32_t now_ms);
    void on_encoder_rotate(int8_t dir, uint32_t now_ms);
    void on_encoder_button(bool down, uint32_t now_ms);
    /** Call every scan: timeouts, macros, power state, deferred saves. */
    void tick(uint32_t now_ms);

    // --- environment -------------------------------------------------------------------------
    void set_usb_suspended(bool suspended) { usb_suspended_ = suspended; }
    void set_host_connected(bool connected);

    // --- outputs -------------------------------------------------------------------------------
    /** Pop one pending protocol event (key/encoder/profile). */
    bool pop_event(HostEvent* out);
    /** True once the web app asked for the bootloader (the main loop reboots after flushing). */
    bool      bootloader_requested() const { return bootloader_requested_; }
    Protocol& protocol() { return protocol_; }

    /** Copy a consistent UI snapshot. Safe to call from core 1. */
    void read_snapshot(UiSnapshot* out) const;

    // --- ExecHost ----------------------------------------------------------------------------
    void switch_profile(ProfileTarget target, const char* id, size_t len) override;
    void timer_action(const Action& action) override;

    // --- ProtocolHost ------------------------------------------------------------------------
    bool        activate_profile(const char* id, size_t len) override;
    void        set_remote_test(bool enabled) override;
    void        request_bootloader() override { bootloader_requested_ = true; }
    void        settings_changed() override;
    void        profiles_changed() override;
    const char* active_profile_id() override { return active_.id; }

    // --- testing / inspection ------------------------------------------------------------------
    const Settings& settings() const { return settings_; }
    const Stats&    stats() const { return stats_; }
    const Timer&    timer() const { return timer_; }
    const Profile&  active_profile() const { return active_; }
    /** Rotation direction swap (a setting, so it can be changed without recompiling). Core 0 only. */
    bool encoder_invert() const { return settings_.encoder_invert; }
    /** Position of the active profile in the profile list (0-based). Core 0 only. */
    int active_index() const { return active_index_; }
    /** True while the profile selector (encoder pressed + rotate) is open. Core 0 only. */
    bool selector_open() const { return snap_.screen == Screen::Selector; }
    /** Profile currently highlighted in the selector (0-based). Core 0 only. */
    int selector_index() const { return snap_.sel_index; }
    /**
   * Tell the app whether a display is fitted (default true). Without one the menu screens are
   * invisible, so a long press must not open them (you would be stuck in a hidden menu); the
   * profile selector keeps working and is shown by the LED instead.
   */
    void set_display_present(bool present) { display_present_ = present; }
    /**
   * Make the encoder BUTTON a fixed "profile" control (default false = old behaviour):
   * click = next profile, long press = previous profile (both wrap around). The click action
   * of the profile is then ignored, and press+rotate (selector) / long press (menu) are off.
   * Rotation keeps its per-profile actions. See cfg::kEncoderButtonSelectsProfile.
   */
    void   set_encoder_button_profiles(bool enabled) { enc_button_profiles_ = enabled; }
    Screen screen() const { return snap_.screen; }
    bool   busy() const { return exec_.busy(); }

private:
    void pump(uint32_t now_ms);
    void dispatch(const GestureEvent& gesture, uint32_t now_ms);
    void dispatch_home(const GestureEvent& gesture, uint32_t now_ms);
    void dispatch_menu(const GestureEvent& gesture);
    void dispatch_selector(const GestureEvent& gesture);
    void fill_selector();
    bool selector_on_menu_entry() const;
    void selector_confirm();
    void selector_step(int dir);
    void dispatch_settings(const GestureEvent& gesture);
    void dispatch_test(const GestureEvent& gesture);
    void dispatch_map(const GestureEvent& gesture);
    void dispatch_stats(const GestureEvent& gesture);
    void dispatch_timer(const GestureEvent& gesture);
    void update_timer(uint32_t now_ms);
    void fill_timer(uint32_t now_ms);

    const Action& key_action(uint8_t key, KeySlot slot) const;
    const Action& enc_action(EncSlot slot) const;

    bool activate_index(uint8_t index);
    void configure_gestures();
    void apply_pending_switch();
    void step_profile(int dir);
    void apply_settings();
    void show_toast(const char* text);
    void push_event(const HostEvent& host_event);
    void go(Screen screen);
    /** What each row of the on-device settings screen shows (the rows actually present depend on the hardware). */
    enum class SettingsItem : uint8_t {
        Os,
        Layout,
        Brightness,
        Dim,
        Off,
        Rotation,
        HomeTimeout,
        ReleaseTrigger,
        Stats,
        UpdateFirmware,
        Info
    };
    SettingsItem settings_item(uint8_t row) const;
    uint8_t      settings_row_count() const;
    void         settings_row_text(uint8_t row, char* out, size_t cap) const;
    void         settings_edit(uint8_t row, int8_t dir);
    void         update_power(uint32_t now_ms);
    void         update_home_timeout(uint32_t now_ms);
    bool         timer_keeps_screen() const;
    void         update_stats(uint32_t now_ms);
    void         fill_stats_page();

    // "Trigger at release" (settings.release_trigger): a key press only arms its action and shows a preview;
    // the action runs when the key is released, unless the knob was turned meanwhile (cancel).
    void          arm_key(uint8_t key, KeySlot slot);
    void          arm_combo(uint8_t combo_index);
    const Action& armed_action(uint8_t key) const;
    void          finish_key(uint8_t key, uint32_t now_ms);
    void          cancel_armed_keys();
    void          clear_armed_keys();
    void          refresh_preview();
    void          count_key(uint8_t key);
    bool          any_armed() const;
    void          refresh_snapshot();
    void          light_key(uint8_t key, uint32_t now_ms);
    bool          map_home() const;
    bool          fn_key_used_ = false;  ///< a key was pressed with the knob held (the peek shows the Fn layer)
    void          update_gesture_mode();
    void          make_note(KeySlot slot, bool combo, const Action& action, char* out, size_t cap) const;
    void          set_exec_note(KeySlot slot, bool combo, const Action& action, uint32_t now_ms);
    void          publish();

    Storage&          fs_;
    Settings          settings_;
    Stats             stats_;
    icons::IconStore* icons_;
    Timer             timer_;
    uint32_t          now_ms_    = 0;      ///< time of the latest input or tick, for actions that arrive without it
    bool              ack_click_ = false;  ///< the knob press that dismissed a finished timer must not also act
    ProfileStore      store_;
    Profile           active_;
    int               active_index_        = 0;
    bool              display_present_     = true;
    bool              enc_button_profiles_ = false;

    GestureEngine gestures_;
    Executor      exec_;
    Protocol      protocol_;

    bool     remote_test_          = false;
    bool     usb_suspended_        = false;
    bool     connected_            = false;
    bool     enc_down_             = false;
    bool     bootloader_requested_ = false;
    bool     confirm_update_       = false;
    uint32_t last_input_ms_        = 0;
    uint32_t settings_dirty_since_ = 0;
    bool     map_fn_               = false;  ///< Map screen: knob held long enough to show the Fn layer
    // The map used as Home: keys that are held or have just run stay lit for a moment
    bool     key_down_[cfg::kKeyCount]      = {};
    uint32_t key_lit_until_[cfg::kKeyCount] = {};
    char     exec_note_[40]                 = {};  ///< the action that has just run, with its gesture (for the map)
    uint32_t exec_note_until_               = 0;
    uint32_t enc_down_since_ms_             = 0;      ///< when the knob went down (the Fn layer shows after kFnShowMs)
    bool     booted_                        = false;  ///< set at the end of init(): profile switches count from then on
    uint32_t boot_ms_                       = 0;
    uint32_t stats_second_ms_               = 0;  ///< time of the last whole second added to the powered time
    uint32_t stats_saved_ms_                = 0;

    struct ArmedKey {
        bool    armed       = false;  ///< pressed, waiting for the release
        bool    cancelled   = false;  ///< the knob was turned: do nothing at release
        KeySlot slot        = KeySlot::Tap;
        bool    combo       = false;  ///< the action is the profile's combo `combo_index`, not a key slot
        uint8_t combo_index = 0;
    };
    ArmedKey armed_[cfg::kKeyCount];

    // Deferred profile switch (applied when no macro is running).
    bool          pending_reload_                 = false;
    bool          pending_switch_                 = false;
    ProfileTarget pending_target_                 = ProfileTarget::Next;
    char          pending_id_[limits::kIdMax + 1] = {};

    // Protocol events (ring buffer)
    HostEvent events_[16];
    uint8_t   ev_head_ = 0, ev_tail_ = 0;

    // UI snapshot: `snap_` is edited by core 0; `shadow_` is the published copy.
    UiSnapshot            snap_;
    UiSnapshot            shadow_;
    std::atomic<uint32_t> seq_{0};
};
