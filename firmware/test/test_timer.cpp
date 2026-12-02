// Unit tests for app/timer.h (countdown, pomodoro, pause/resume, clock wrap).
#include "app/timer.h"
#include "test_util.h"

using Op = Timer::Op;

static void countdown_runs_and_finishes() {
    Timer timer;
    timer.apply(Op::Start, false, 90, 1000);
    CHECK(timer.state() == Timer::State::Running);
    CHECK_EQ(timer.remaining_s(1000), 90u);
    CHECK_EQ(timer.remaining_s(1001), 90u);  // rounded up
    CHECK_EQ(timer.remaining_s(31000), 60u);
    CHECK(timer.tick(90999) == Timer::Event::None);
    CHECK(timer.tick(91000) == Timer::Event::Finished);
    CHECK(timer.state() == Timer::State::Finished);
    CHECK_EQ(timer.remaining_s(91000), 0u);
    CHECK(timer.acknowledge());
    CHECK(timer.state() == Timer::State::Idle);
}

static void finished_clears_by_itself() {
    Timer timer;
    timer.apply(Op::Start, false, 1, 0);
    CHECK(timer.tick(1000) == Timer::Event::Finished);
    timer.tick(1000 + cfg::kTimerFinishedHoldS * 1000u - 1);
    CHECK(timer.state() == Timer::State::Finished);
    timer.tick(1000 + cfg::kTimerFinishedHoldS * 1000u);
    CHECK(timer.state() == Timer::State::Idle);
}

static void pause_and_resume_keep_the_time_left() {
    Timer timer;
    timer.apply(Op::Start, false, 60, 0);
    timer.apply(Op::Toggle, false, 0, 20000);  // running -> paused with 40 s left
    CHECK(timer.state() == Timer::State::Paused);
    CHECK_EQ(timer.remaining_s(500000), 40u);  // time passes, nothing moves
    timer.tick(500000);
    CHECK(timer.state() == Timer::State::Paused);
    timer.apply(Op::Toggle, false, 0, 500000);  // resume
    CHECK(timer.state() == Timer::State::Running);
    CHECK_EQ(timer.remaining_s(510000), 30u);
    CHECK(timer.tick(540000) == Timer::Event::Finished);
}

static void start_resumes_a_paused_timer_but_explicit_start_restarts() {
    Timer timer;
    timer.apply(Op::Start, false, 60, 0);
    timer.apply(Op::Pause, false, 0, 30000);
    timer.apply(Op::Start, false, 0, 40000);  // no parameters: resume
    CHECK_EQ(timer.remaining_s(40000), 30u);
    timer.apply(Op::Pause, false, 0, 40000);
    timer.apply(Op::Start, false, 10, 50000);  // with seconds: restart
    CHECK_EQ(timer.remaining_s(50000), 10u);
}

static void toggle_and_start_use_the_selected_preset() {
    Timer timer;
    CHECK_EQ(timer.preset(), 0);  // pomodoro
    timer.step_preset(1);
    timer.step_preset(1);  // 120 s
    timer.apply(Op::Toggle, false, 0, 0);
    CHECK(!timer.pomodoro());
    CHECK_EQ(timer.remaining_s(0), 120u);
    timer.step_preset(1);  // ignored while running
    CHECK_EQ(timer.preset(), 2);
}

static void presets_wrap_around() {
    Timer timer;
    timer.step_preset(-1);
    CHECK_EQ(timer.preset(), timer.preset_count() - 1);
    timer.step_preset(1);
    CHECK_EQ(timer.preset(), 0);
}

static void pomodoro_cycles_with_a_long_break() {
    Timer    timer;
    uint32_t now = 0;
    timer.apply(Op::Start, true, 0, now);
    CHECK(timer.pomodoro());
    CHECK(timer.phase() == Timer::Phase::Work);
    CHECK_EQ(timer.remaining_s(now), cfg::kPomodoroWorkS);
    for (int round = 1; round <= cfg::kPomodoroCycles; ++round) {
        now += cfg::kPomodoroWorkS * 1000u;
        CHECK(timer.tick(now) == Timer::Event::PhaseChanged);
        if (round < cfg::kPomodoroCycles) {
            CHECK(timer.phase() == Timer::Phase::Break);
            CHECK_EQ(timer.remaining_s(now), cfg::kPomodoroBreakS);
            now += cfg::kPomodoroBreakS * 1000u;
            CHECK(timer.tick(now) == Timer::Event::PhaseChanged);
            CHECK(timer.phase() == Timer::Phase::Work);
        }
    }
    CHECK(timer.phase() == Timer::Phase::LongBreak);
    CHECK_EQ(timer.cycle(), 0);
    CHECK(timer.state() == Timer::State::Running);
}

static void late_tick_does_not_lose_time() {
    Timer timer;
    timer.apply(Op::Start, true, 0, 0);
    // The loop was blocked for 10 s past the end of the work phase: the break starts from when it was due.
    CHECK(timer.tick(cfg::kPomodoroWorkS * 1000u + 10000) == Timer::Event::PhaseChanged);
    CHECK_EQ(timer.remaining_s(cfg::kPomodoroWorkS * 1000u + 10000), cfg::kPomodoroBreakS - 10);
}

static void works_across_the_clock_wrap() {
    Timer          timer;
    const uint32_t start = 0xFFFFFFFFu - 5000u;
    timer.apply(Op::Start, false, 30, start);
    CHECK_EQ(timer.remaining_s(start + 10000u), 20u);  // now has wrapped to a small number
    CHECK(timer.tick(start + 29999u) == Timer::Event::None);
    CHECK(timer.tick(start + 30000u) == Timer::Event::Finished);
}

static void fraction_and_limits() {
    Timer timer;
    timer.apply(Op::Start, false, 100, 0);
    CHECK_EQ(timer.fraction_left(0), 1000);
    CHECK_EQ(timer.fraction_left(50000), 500);
    timer.apply(Op::Start, false, 99999999, 0);  // clamped to the maximum
    CHECK_EQ(timer.total_s(), cfg::kTimerMaxS);
    timer.apply(Op::Reset, false, 0, 0);
    CHECK(!timer.active());
    CHECK_EQ(timer.remaining_s(0), 0u);
}

// ---- the user's own countdowns ---------------------------------------------------------------------------------------

static void custom_timers_join_the_list_in_order_of_length() {
    Timer timer;
    CHECK_EQ(timer.preset_count(), 1 + Timer::kBuiltinCount);
    const uint32_t mine[] = {240, 90, 7200};
    timer.set_custom(mine, 3);
    CHECK_EQ(timer.preset_count(), 1 + Timer::kBuiltinCount + 3);
    CHECK_EQ(timer.preset_seconds(0), 0u);  // pomodoro stays first
    CHECK_EQ(timer.preset_seconds(1), 60u);
    CHECK_EQ(timer.preset_seconds(2), 90u);  // 1:30
    CHECK_EQ(timer.preset_seconds(3), 120u);
    CHECK_EQ(timer.preset_seconds(4), 180u);
    CHECK_EQ(timer.preset_seconds(5), 240u);  // 4:00 between 3 and 5 minutes
    CHECK_EQ(timer.preset_seconds(6), 300u);
    CHECK_EQ(timer.preset_seconds(timer.preset_count() - 1), 7200u);
    // and the knob walks through them
    timer.step_preset(1);
    timer.step_preset(1);
    timer.step_preset(1);
    timer.step_preset(1);
    timer.step_preset(1);
    CHECK_EQ(timer.selected_seconds(), 240u);
    timer.apply(Timer::Op::Toggle, false, 0, 0);
    CHECK_EQ(timer.remaining_s(0), 240u);
    CHECK_EQ(timer.total_s(), 240u);
}

static void duplicates_and_bad_values_are_dropped() {
    Timer          timer;
    const uint32_t mine[] = {300, 4, 99999999, 240, 240};  // 300 exists already, 4 s too short, one too long
    timer.set_custom(mine, 5);
    CHECK_EQ(timer.preset_count(), 1 + Timer::kBuiltinCount + 1);  // only 240 is new
    bool found = false;
    for (uint8_t index = 0; index < timer.preset_count(); ++index)
        found = found || timer.preset_seconds(index) == 240u;
    CHECK(found);
}

static void the_selection_survives_a_change_of_list() {
    Timer          timer;
    const uint32_t first[] = {240};
    timer.set_custom(first, 1);
    while (timer.selected_seconds() != 240u)
        timer.step_preset(1);
    const uint32_t second[] = {240, 45};
    timer.set_custom(second, 2);
    CHECK_EQ(timer.selected_seconds(), 240u);  // still the 4 minutes, at its new index
    timer.set_custom(nullptr, 0);              // the user's timers are removed
    CHECK_EQ(timer.selected_seconds(), 0u);    // back to the pomodoro
}

static void the_list_is_capped() {
    Timer          timer;
    const uint32_t many[] = {10, 20, 30, 40, 50, 61, 62, 63, 64};
    timer.set_custom(many, 9);
    CHECK_EQ(timer.preset_count(), 1 + Timer::kBuiltinCount + Timer::kMaxCustom);
    CHECK(timer.preset_count() <= Timer::kMaxPresets);
}

int main() {
    countdown_runs_and_finishes();
    finished_clears_by_itself();
    pause_and_resume_keep_the_time_left();
    start_resumes_a_paused_timer_but_explicit_start_restarts();
    toggle_and_start_use_the_selected_preset();
    custom_timers_join_the_list_in_order_of_length();
    duplicates_and_bad_values_are_dropped();
    the_selection_survives_a_change_of_list();
    the_list_is_capped();
    presets_wrap_around();
    pomodoro_cycles_with_a_long_break();
    late_tick_does_not_lose_time();
    works_across_the_clock_wrap();
    fraction_and_limits();
    return test_failures();
}
