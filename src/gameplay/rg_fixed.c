#include "gameplay/rg_fixed.h"

/* Divides `num` by `den` (> 0), rounding half away from zero. Magnitudes here
 * are tiny relative to int64, so the intermediate sum cannot overflow. */
static int64_t rg_fx_div_round(int64_t num, int64_t den) {
    if (den < 0) {
        num = -num;
        den = -den;
    }
    if (num >= 0) {
        return (num + den / 2) / den;
    }
    return -(((-num) + den / 2) / den);
}

rg_fx_t rg_fx_from_int(int value) { return (rg_fx_t)((int64_t)value * RG_FX_ONE); }

rg_fx_t rg_fx_from_double(double value) {
    /* Round half away from zero without libm: the cartridge build does not link
     * it, and we avoid depending on libm's rounding behaviour. */
    double scaled = value * (double)RG_FX_ONE;
    double rounded = scaled >= 0.0 ? scaled + 0.5 : scaled - 0.5;
    return (rg_fx_t)rounded;
}

double rg_fx_to_double(rg_fx_t value) { return (double)value / (double)RG_FX_ONE; }

int rg_fx_round(rg_fx_t value) { return (int)rg_fx_div_round((int64_t)value, RG_FX_ONE); }

rg_fx_t rg_fx_mul(rg_fx_t a, rg_fx_t b) {
    return (rg_fx_t)rg_fx_div_round((int64_t)a * (int64_t)b, RG_FX_ONE);
}

rg_fx_t rg_fx_div(rg_fx_t a, rg_fx_t b) {
    if (b == 0) {
        return 0;
    }
    return (rg_fx_t)rg_fx_div_round((int64_t)a * RG_FX_ONE, (int64_t)b);
}

rg_fx_t rg_fx_mul_fx_div(rg_fx_t a, rg_fx_t b, rg_fx_t c) {
    if (c == 0) {
        return 0;
    }
    return (rg_fx_t)rg_fx_div_round((int64_t)a * (int64_t)b, (int64_t)c);
}

rg_fx_t rg_fx_mul_int_div(rg_fx_t a, int32_t numerator, int32_t denominator) {
    if (denominator == 0) {
        return 0;
    }
    return (rg_fx_t)rg_fx_div_round((int64_t)a * (int64_t)numerator, (int64_t)denominator);
}

rg_fx_t rg_fx_clamp(rg_fx_t value, rg_fx_t low, rg_fx_t high) {
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}
