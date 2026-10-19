#include "ui/rg_ui_fx.h"

/*
 * Pure integer easing helpers for the presentation layer. No floats (AGENTS.md
 * reserves those for non-gameplay cosmetics only, and cross-platform replays
 * prefer integers), no state, no time source beyond the frame stamps passed in.
 */

uint64_t rg_fx_elapsed(uint64_t start, uint64_t now) {
    if (start == RG_FX_NEVER || now <= start) {
        return 0;
    }
    return now - start;
}

bool rg_fx_running(uint64_t start, uint64_t now, uint64_t duration) {
    if (start == RG_FX_NEVER || duration == 0) {
        return false;
    }
    return rg_fx_elapsed(start, now) < duration;
}

int rg_fx_ramp(uint64_t start, uint64_t now, uint64_t duration, int from, int to) {
    uint64_t elapsed;

    if (start == RG_FX_NEVER || duration == 0) {
        return to;
    }
    elapsed = rg_fx_elapsed(start, now);
    if (elapsed >= duration) {
        return to;
    }
    return (int)((int64_t)from +
                 ((int64_t)to - (int64_t)from) * (int64_t)elapsed / (int64_t)duration);
}

int rg_fx_ease_out(uint64_t start, uint64_t now, uint64_t duration, int from, int to) {
    uint64_t elapsed;
    int64_t t;
    int64_t d;
    int64_t curve;

    if (start == RG_FX_NEVER || duration == 0) {
        return to;
    }
    elapsed = rg_fx_elapsed(start, now);
    if (elapsed >= duration) {
        return to;
    }
    /* Ease-out quad: with p = t/d the blend factor is 2p - p^2, computed as
     * t * (2d - t) / d^2 to stay in integer arithmetic. Durations here are
     * frame counts well under 1000, so d * d cannot overflow int64. */
    t = (int64_t)elapsed;
    d = (int64_t)duration;
    curve = t * (2 * d - t);
    return (int)((int64_t)from + ((int64_t)to - (int64_t)from) * curve / (d * d));
}

int rg_fx_blink(uint64_t now, uint64_t half_period) {
    if (half_period == 0) {
        return 1;
    }
    return (((now / half_period) % 2) == 0) ? 1 : 0;
}

int rg_fx_breath(uint64_t now, int amplitude, uint64_t half_period) {
    uint64_t half;
    uint64_t cycle;

    if (half_period == 0 || amplitude <= 0) {
        return 0;
    }
    half = half_period;
    cycle = now % (2 * half);
    if (cycle < half) {
        return (int)((cycle * (uint64_t)amplitude) / half);
    }
    return (int)(((2 * half - cycle) * (uint64_t)amplitude) / half);
}

int rg_fx_approach(int current, int target, int max_step) {
    int64_t distance;

    if (max_step <= 0) {
        return current;
    }
    distance = (int64_t)target - (int64_t)current;
    if (distance > (int64_t)max_step) {
        return current + max_step;
    }
    if (distance < -(int64_t)max_step) {
        return current - max_step;
    }
    return target;
}
