/**
 * @file action.h
 * @brief The in-memory form of a profile action (SPEC.md 5.3). Plain data, no logic.
 *
 * WHERE TO TOUCH: to add a new action type
 *   1. add a value to ActionType here,
 *   2. parse it in storage/profile_parser.cpp (parse_action) and add it to
 *      schema/profile.schema.json,
 *   3. execute it in actions/executor.cpp,
 *   4. add a test in test/test_profile_parser.cpp and test/test_executor.cpp.
 */
#pragma once

#include <cstdint>

#include "actions/hid_keys.h"

enum class ActionType : uint8_t {
    None = 0,  ///< do nothing
    Keys,      ///< key combination (mods + keys), held while the physical key is held
    Text,      ///< type a string (pool[off .. off+len))
    Seq,       ///< sequence of steps (Profile::steps[off .. off+len)); `sub` = SeqLoop, `amount` = repeat count
    Media,     ///< consumer-control usage in `code`
    Mouse,     ///< scroll / horizontal scroll / click, see MouseKind
    Profile,   ///< switch profile, see ProfileTarget
    Delay,     ///< only inside a Seq: wait `amount` milliseconds
    Timer,  ///< timer / pomodoro control: `sub` = Timer::Op, `amount` = 1 for pomodoro, `code` = seconds (0 = preset)
};

enum class MouseKind : uint8_t { Scroll = 0, HScroll = 1, Click = 2 };

/** Bits for Action::code when type == Mouse and kind == Click. */
constexpr uint16_t kMouseLeft = 1, kMouseRight = 2, kMouseMiddle = 4;

enum class ProfileTarget : uint8_t { Next = 0, Prev = 1, ById = 2 };

/** Seq: how the steps repeat (Action::sub). `amount` holds the repeat count (1..255) for SeqLoop::Once. */
enum class SeqLoop : uint8_t { Once = 0, Toggle = 1, Held = 2 };

/** One action. Fixed size so profiles never need dynamic allocation. */
struct Action {
    ActionType type                         = ActionType::None;
    uint8_t    sub                          = 0;  ///< MouseKind, ProfileTarget or Timer::Op
    uint8_t    mods                         = 0;  ///< Keys: modifier bits (may contain kModPrimary)
    uint8_t    nkeys                        = 0;  ///< Keys: number of entries in keys[]
    uint8_t    keys[hidkeys::kMaxComboKeys] = {};
    uint16_t   code                         = 0;  ///< Media: consumer usage; Mouse click: button mask
    int16_t    amount                       = 0;  ///< Mouse scroll: signed amount; Delay: milliseconds
    uint16_t   off                          = 0;  ///< Text/ById: pool offset; Seq: first step index
    uint16_t   len                          = 0;  ///< Text/ById: length; Seq: step count
};
