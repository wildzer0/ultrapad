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
    CHECK_EQ(timer.preset(), Timer::kPresetCount - 1);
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

int main() {
    countdown_runs_and_finishes();
    finished_clears_by_itself();
    pause_and_resume_keep_the_time_left();
    start_resumes_a_paused_timer_but_explicit_start_restarts();
    toggle_and_start_use_the_selected_preset();
    presets_wrap_around();
    pomodoro_cycles_with_a_long_break();
    late_tick_does_not_lose_time();
    works_across_the_clock_wrap();
    fraction_and_limits();
    return test_failures();
}
