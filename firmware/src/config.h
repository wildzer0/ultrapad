/**
 * @file config.h
 * @brief Single place for every pin number and tunable constant.
 *
 * WHERE TO TOUCH:
 *  - Changed a wire?  Edit the pin tables here AND SPEC.md section 2.3 AND
 *    hardware/wiring.md. Nothing else in the code base may contain a GPIO number.
 *  - Want different timings (long press, debounce, dim timeout)?  Edit the
 *    "Timing" section below.
 *
 * This header has NO dependency on the Pico SDK, so the host-side unit tests
 * can include it too.
 */
#pragma once

#include <cstdint>

namespace cfg {

// ---------------------------------------------------------------------------
// Pins (see SPEC.md 2.3 and hardware/wiring.md)
// ---------------------------------------------------------------------------

/** Number of mechanical keys. */
constexpr uint8_t kKeyCount = 9;

/** GPIO of each key, in order K1..K9 (row by row, top-left to bottom-right). */
constexpr uint8_t kKeyPins[kKeyCount] = {2, 1, 0, 5, 4, 3, 14, 7, 6};

// Rotary encoder (KY-040 module, EC11). Switches pull the GPIO to GND.
constexpr uint8_t kEncoderPinA  = 20;  ///< CLK
constexpr uint8_t kEncoderPinB  = 21;  ///< DT
constexpr uint8_t kEncoderPinSw = 22;  ///< push button

// GC9A01 round display on SPI1 (used by the LCD core, phase 3).
constexpr uint8_t kLcdPinDc        = 8;
constexpr uint8_t kLcdPinCs        = 9;
constexpr uint8_t kLcdPinSck       = 10;
constexpr uint8_t kLcdPinMosi      = 11;
constexpr uint8_t kLcdPinRst       = 12;
constexpr uint8_t kLcdPinBacklight = 13;  ///< PWM brightness (only if kLcdHasBacklightPin)

/**
 * Does the display module expose a backlight pin? The 7-pin GC9A01 modules (RST CS DC SDA SCL
 * GND VCC) do NOT: the backlight is always on, fed from VCC. In that case no PWM is set up,
 * brightness cannot be changed, and "screen off" blanks the panel (display-off command).
 */
constexpr bool kLcdHasBacklightPin = false;

/**
 * Set to false to run without the display (broken or unplugged module): core 1 only idles (it
 * must still run: flash writes need it), no LCD pin is touched, everything else (keys, encoder, profiles, web app) works as usual.
 * Note: with the module still powered, its backlight stays lit; unplug VCC to turn it off.
 */
constexpr bool kLcdEnabled = true;  // new module fitted (2026-11-30); set false to run without a display

/**
 * What "screen off" does. Without a BL pin the backlight cannot be switched off, and blanking the panel
 * leaves a white glow, so the pad draws a dark standby logo instead and keeps the panel on. With a BL pin
 * the screen really goes dark and the logo is not needed.
 */
constexpr bool kStandbyLogo = !kLcdHasBacklightPin;

/// The map used as Home (home style "map"): how long a key stays lit after it is pressed / run (a tap is shorter than
/// a display frame), and how long the knob must be held before the map shows the Fn layer (a click must not flicker).
constexpr uint32_t kKeyLitMs = 250;
constexpr uint32_t kFnShowMs = 500;
/// How long the line under the map keeps naming the action that has just run (with its gesture)
constexpr uint32_t kMapNoteMs = 1500;

/**
 * SPI clock of the display. The GC9A01 accepts 40+ MHz, but hand-soldered flying wires do not:
 * corrupted pixels (coloured vertical lines) show up. Start low; raise it step by step.
 */
constexpr uint32_t kLcdSpiHz =
    10 * 1000 * 1000;  // worked on these wires before; if coloured vertical lines appear, go back to 4 MHz

/**
 * Diagnostic: when true the LCD core skips LVGL and just draws a fixed test pattern (four
 * colour bands red/green/blue/white, a white border, a white square in the top-left corner).
 * Use it to tell a wiring/init problem from a UI problem. Keep false for normal use.
 */
constexpr bool kLcdSelfTest = false;

/**
 * The encoder BUTTON only switches profiles: click = next, long press = previous. Fixed and
 * simple on purpose (no combos to remember); the knob rotation stays fully configurable per
 * profile. Set to false for the full gesture set (button action, press+rotate selector, menu
 * on long press), which is what you want once a display is fitted.
 */
constexpr bool kEncoderButtonSelectsProfile = false;  // display fitted: full gestures (selector, menu)

/** Blink the on-board LED N times when profile N (1-based) becomes active, and at power-up. */
constexpr bool     kProfileBlinkEnabled = false;
constexpr uint32_t kProfileBlinkOnMs    = 120;
constexpr uint32_t kProfileBlinkOffMs   = 220;

/** Blink the on-board LED to show the firmware is alive. Off by default (it is distracting). */
constexpr bool kHeartbeatEnabled = false;

/** On-board LED used as a heartbeat (25 on the original Pico). */
#ifdef PICO_DEFAULT_LED_PIN
constexpr uint8_t kHeartbeatLedPin = PICO_DEFAULT_LED_PIN;
#else
constexpr uint8_t kHeartbeatLedPin = 25;
#endif

// ---------------------------------------------------------------------------
// Encoder behaviour
// ---------------------------------------------------------------------------

/** Quadrature transitions per mechanical detent (EC11 is normally 4, some are 2). */
constexpr int8_t kEncoderStepsPerDetent = 4;

/** Set to true if turning clockwise is reported as counter-clockwise. */
constexpr bool kEncoderInvert =
    true;  // DEFAULT of the "enc_invert" setting (editable in the web app); verified: this wiring reported clockwise as -1

// ---------------------------------------------------------------------------
// Timing (milliseconds)
// ---------------------------------------------------------------------------

constexpr uint32_t kScanPeriodMs       = 1;    ///< input scan period
constexpr uint32_t kDebounceMs         = 5;    ///< a level must be stable this long
constexpr uint32_t kBootSettleMs       = 5;    ///< wait after enabling pull-ups at boot
constexpr uint32_t kHeartbeatPeriodMs  = 500;  ///< LED toggle period
constexpr uint32_t kEncoderLongPressMs = 600;  ///< encoder held this long (no rotation) = menu
constexpr uint32_t kKeyHoldMs          = 400;  ///< key held this long = `hold` action (if defined)
constexpr uint32_t kTapPulseMs         = 20;   ///< minimum press length of a quick tap
constexpr uint32_t kComboMs            = 50;   ///< two keys pressed within this time make a combo
constexpr uint32_t kTapMs              = 200;  ///< a further tap within this time continues a double / triple tap
constexpr uint32_t kTypeIntervalMs     = 6;    ///< delay between key press/release when typing text
constexpr uint32_t kLoopGapMs          = 20;   ///< pause between two rounds of a repeating macro (never spin the USB)

// ---------------------------------------------------------------------------
// Timer and pomodoro (SPEC.md 11, step 8.2), in seconds
// ---------------------------------------------------------------------------

constexpr uint32_t kPomodoroWorkS      = 25 * 60;  ///< focus phase
constexpr uint32_t kPomodoroBreakS     = 5 * 60;   ///< short break after each focus phase
constexpr uint32_t kPomodoroLongS      = 15 * 60;  ///< long break after kPomodoroCycles focus phases
constexpr uint8_t  kPomodoroCycles     = 4;
constexpr uint32_t kTimerMaxS          = 12 * 60 * 60;  ///< longest countdown a profile can ask for
constexpr uint32_t kTimerFinishedHoldS = 120;  ///< a finished countdown shows "Time!" this long if nobody reacts

}  // namespace cfg
