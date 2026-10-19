#include "tests/rg_test.h"
#include "ui/rg_ui_fx.h"

static void elapsed_counts_frames_since_start(void) {
    RG_CHECK_EQ_INT(rg_fx_elapsed(RG_FX_NEVER, 1000), 0);
    RG_CHECK_EQ_INT(rg_fx_elapsed(0, 0), 0);
    RG_CHECK_EQ_INT(rg_fx_elapsed(10, 10), 0);
    RG_CHECK_EQ_INT(rg_fx_elapsed(10, 13), 3);
    /* A start stamp in the future never wraps to a huge elapsed count. */
    RG_CHECK_EQ_INT(rg_fx_elapsed(100, 4), 0);
}

static void running_respects_the_duration(void) {
    RG_CHECK(!rg_fx_running(RG_FX_NEVER, 50, 8));
    RG_CHECK(!rg_fx_running(0, 50, 0));
    RG_CHECK(rg_fx_running(40, 40, 8));
    RG_CHECK(rg_fx_running(40, 47, 8));
    RG_CHECK(!rg_fx_running(40, 48, 8));
    RG_CHECK(!rg_fx_running(40, 400, 8));
}

static void ramp_interpolates_and_settles(void) {
    /* Never started and degenerate durations are settled states. */
    RG_CHECK_EQ_INT(rg_fx_ramp(RG_FX_NEVER, 0, 8, 0, 100), 100);
    RG_CHECK_EQ_INT(rg_fx_ramp(0, 4, 0, 0, 100), 100);
    RG_CHECK_EQ_INT(rg_fx_ramp(0, 0, 8, 0, 100), 0);
    RG_CHECK_EQ_INT(rg_fx_ramp(0, 4, 8, 0, 100), 50);
    RG_CHECK_EQ_INT(rg_fx_ramp(0, 8, 8, 0, 100), 100);
    RG_CHECK_EQ_INT(rg_fx_ramp(0, 999, 8, 0, 100), 100);
    /* Descending ramps are just as valid (floats rising, counters falling). */
    RG_CHECK_EQ_INT(rg_fx_ramp(0, 4, 8, 0, -14), -7);
    RG_CHECK_EQ_INT(rg_fx_ramp(0, 8, 8, 0, -14), -14);
}

static void ramp_is_monotonic(void) {
    int previous = -1000;
    uint64_t now;

    for (now = 0; now < 60; now++) {
        int value = rg_fx_ramp(10, 10 + now, 40, -100, 100);
        RG_CHECK(value >= previous);
        previous = value;
    }
    previous = 1000;
    for (now = 0; now < 60; now++) {
        int value = rg_fx_ramp(10, 10 + now, 40, 100, -100);
        RG_CHECK(value <= previous);
        previous = value;
    }
}

static void ease_out_starts_faster_than_linear(void) {
    uint64_t duration = 20;
    uint64_t now;

    for (now = 1; now < duration; now++) {
        int linear = rg_fx_ramp(0, now, duration, 0, 100);
        int eased = rg_fx_ease_out(0, now, duration, 0, 100);

        RG_CHECK(eased >= linear);
        RG_CHECK(eased <= 100);
    }
    RG_CHECK_EQ_INT(rg_fx_ease_out(0, 0, duration, 0, 100), 0);
    RG_CHECK_EQ_INT(rg_fx_ease_out(0, duration, duration, 0, 100), 100);
    RG_CHECK_EQ_INT(rg_fx_ease_out(RG_FX_NEVER, 0, duration, 0, 100), 100);
    RG_CHECK_EQ_INT(rg_fx_ease_out(0, 5, 0, 0, 100), 100);
}

static void blink_toggles_every_half_period(void) {
    RG_CHECK_EQ_INT(rg_fx_blink(0, 12), 1);
    RG_CHECK_EQ_INT(rg_fx_blink(11, 12), 1);
    RG_CHECK_EQ_INT(rg_fx_blink(12, 12), 0);
    RG_CHECK_EQ_INT(rg_fx_blink(23, 12), 0);
    RG_CHECK_EQ_INT(rg_fx_blink(24, 12), 1);
    /* A zero period pins the prompt on instead of dividing by zero. */
    RG_CHECK_EQ_INT(rg_fx_blink(7, 0), 1);
}

static void breath_is_a_triangle_wave(void) {
    RG_CHECK_EQ_INT(rg_fx_breath(0, 3, 40), 0);
    RG_CHECK_EQ_INT(rg_fx_breath(40, 3, 40), 3);
    RG_CHECK_EQ_INT(rg_fx_breath(80, 3, 40), 0);
    RG_CHECK_EQ_INT(rg_fx_breath(20, 3, 40), 1);
    /* Degenerate inputs stay in range instead of wrapping. */
    RG_CHECK_EQ_INT(rg_fx_breath(7, 3, 0), 0);
    RG_CHECK_EQ_INT(rg_fx_breath(7, 0, 40), 0);
    RG_CHECK_EQ_INT(rg_fx_breath(7, -5, 40), 0);
}

static void breath_never_exceeds_its_amplitude(void) {
    uint64_t now;

    for (now = 0; now < 500; now++) {
        int value = rg_fx_breath(now, 4, 17);
        RG_CHECK(value >= 0);
        RG_CHECK(value <= 4);
    }
}

static void approach_steps_towards_the_target(void) {
    /* Inside the step it converges immediately. */
    RG_CHECK_EQ_INT(rg_fx_approach(100, 100, 7), 100);
    RG_CHECK_EQ_INT(rg_fx_approach(100, 104, 7), 104);
    RG_CHECK_EQ_INT(rg_fx_approach(100, 96, 7), 96);
    /* Beyond it moves one step at a time, in both directions. */
    RG_CHECK_EQ_INT(rg_fx_approach(100, 50, 7), 93);
    RG_CHECK_EQ_INT(rg_fx_approach(100, 150, 7), 107);
    /* A non-positive step freezes the value (an intentional hold). */
    RG_CHECK_EQ_INT(rg_fx_approach(100, 50, 0), 100);
    RG_CHECK_EQ_INT(rg_fx_approach(100, 50, -3), 100);
}

static void approach_converges_and_never_overshoots(void) {
    int value = 0;
    int target = 40;
    int step = 3;
    int i;

    for (i = 0; i < 100; i++) {
        int next = rg_fx_approach(value, target, step);
        RG_CHECK(next >= value - step && next <= value + step);
        value = next;
    }
    RG_CHECK_EQ_INT(value, target);
}

int main(void) {
    RG_RUN(elapsed_counts_frames_since_start);
    RG_RUN(running_respects_the_duration);
    RG_RUN(ramp_interpolates_and_settles);
    RG_RUN(ramp_is_monotonic);
    RG_RUN(ease_out_starts_faster_than_linear);
    RG_RUN(blink_toggles_every_half_period);
    RG_RUN(breath_is_a_triangle_wave);
    RG_RUN(breath_never_exceeds_its_amplitude);
    RG_RUN(approach_steps_towards_the_target);
    RG_RUN(approach_converges_and_never_overshoots);
    return rg_test_report();
}
