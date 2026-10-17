#ifndef RG_FIXED_H
#define RG_FIXED_H

#include <stdint.h>

/*
 * Q16.16 fixed-point arithmetic for resolved gameplay values.
 *
 * The deterministic rules (stats, damage, crits, rolls) must not use floating
 * point: the cartridge re-runs on-chain and results have to be reproducible
 * bit-for-bit. Values are stored as int32 with 16 fractional bits; every
 * operation rounds once, half away from zero, and only relies on well-defined
 * integer semantics.
 *
 * Range: [-32768, 32767.99998]. The balance data peaks well below that
 * (player HP ~1.5k, damage < 300), and all CSV constants are whole numbers,
 * so the load-time `rg_fx_from_double` conversion is exact for the shipped
 * data. Floats may only cross this boundary at load time or in tests.
 */

typedef int32_t rg_fx_t;

#define RG_FX_FRAC_BITS 16
#define RG_FX_ONE ((rg_fx_t)(1 << RG_FX_FRAC_BITS))
#define RG_FX_MAX ((rg_fx_t)0x7FFFFFFF)
#define RG_FX_MIN ((rg_fx_t)0x80000000)

/* Exact for values that fit in the range. */
rg_fx_t rg_fx_from_int(int value);

/* Load-time boundary: converts a parsed CSV double to fixed point. */
rg_fx_t rg_fx_from_double(double value);

/* Presentation/diagnostic boundary. Never used to resolve outcomes. */
double rg_fx_to_double(rg_fx_t value);

/* Rounds to the nearest integer, half away from zero. */
int rg_fx_round(rg_fx_t value);

rg_fx_t rg_fx_mul(rg_fx_t a, rg_fx_t b);
rg_fx_t rg_fx_div(rg_fx_t a, rg_fx_t b);
/* a * b / c, all fixed point (single rounding). */
rg_fx_t rg_fx_mul_fx_div(rg_fx_t a, rg_fx_t b, rg_fx_t c);
/* a * numerator / denominator with an exact rational scalar (single rounding).
 * Used for the rule constants: weak 3/4, vulnerable 5/4, affinity 6/5. */
rg_fx_t rg_fx_mul_int_div(rg_fx_t a, int32_t numerator, int32_t denominator);

rg_fx_t rg_fx_clamp(rg_fx_t value, rg_fx_t low, rg_fx_t high);

#endif /* RG_FIXED_H */
