#ifndef RG_UI_FX_H
#define RG_UI_FX_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Frame-stamped presentation effects (ADR-0008).
 *
 * Every helper is integer-only and a pure function of the frame stamps it is
 * given, so an effect replays byte-identically in the headless emulator and
 * on-chain. Nothing in here is ever read by `src/gameplay` and nothing in here
 * reaches the output card (INV-3): effects are advanced on the update path and
 * only read by the renderer.
 *
 * A "start stamp" of RG_FX_NEVER means the effect never began, which every
 * helper treats as *settled* (the effect's resting value, never mid-flight).
 */

/* Sentinel for "no effect has ever started here". */
#define RG_FX_NEVER UINT64_MAX

/* Frames elapsed since `start`, saturated. Returns 0 both when the effect has
 * never started and when `start` is in the future (a clock read one frame
 * early, or a defensive copy of stale state). */
uint64_t rg_fx_elapsed(uint64_t start, uint64_t now);

/* True while `duration` frames have not yet passed since `start`. A never-started
 * effect is never running; a `duration` of 0 is never running either. */
bool rg_fx_running(uint64_t start, uint64_t now, uint64_t duration);

/* Linear ramp from `from` to `to` over `duration` frames, settling on `to`
 * afterwards (and on `to` when `start` is RG_FX_NEVER). */
int rg_fx_ramp(uint64_t start, uint64_t now, uint64_t duration, int from, int to);

/* Same as rg_fx_ramp with an ease-out (fast start, slow finish) curve. */
int rg_fx_ease_out(uint64_t start, uint64_t now, uint64_t duration, int from, int to);

/* 1 during the first half-period of `half_period` frames, else 0. A
 * `half_period` of 0 pins the value to 1 (never toggles). */
int rg_fx_blink(uint64_t now, uint64_t half_period);

/* Triangle wave over [0, amplitude], cycling 0 -> amplitude -> 0 every
 * `half_period` frames in each direction. Used for "breathing" text. Returns 0
 * for a non-positive `half_period` or `amplitude`. */
int rg_fx_breath(uint64_t now, int amplitude, uint64_t half_period);

/* Moves `current` towards `target` by at most `max_step` frames' worth of
 * change (an integer-only easing step: bars and counters converge instead of
 * snapping). A non-positive `max_step` leaves `current` untouched. */
int rg_fx_approach(int current, int target, int max_step);

#endif /* RG_UI_FX_H */
