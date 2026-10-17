#include "gameplay/rg_fixed.h"
#include "tests/rg_test.h"

static double rg_fabs(double v) {
    return v < 0.0 ? -v : v;
}

#define RG_CHECK_FX_NEAR(actual, expected, tol)                                                    \
    do {                                                                                           \
        double rg_fx_a = rg_fx_to_double(actual);                                                  \
        double rg_fx_e = rg_fx_to_double(expected);                                                \
        rg_test_checks++;                                                                          \
        if (rg_fabs(rg_fx_a - rg_fx_e) > (tol)) {                                                  \
            rg_test_failures++;                                                                    \
            fprintf(stderr, "  FAIL %s:%d: %s ~ %s (%.6f != %.6f)\n", __FILE__, __LINE__, #actual, \
                    #expected, rg_fx_a, rg_fx_e);                                                  \
        }                                                                                          \
    } while (0)

static void test_fixed_conversions(void) {
    RG_CHECK_EQ_INT(rg_fx_from_int(0), 0);
    RG_CHECK_EQ_INT(rg_fx_from_int(1), 65536);
    RG_CHECK_EQ_INT(rg_fx_from_int(-2), -131072);
    RG_CHECK_EQ_INT(rg_fx_from_double(500.0), rg_fx_from_int(500));
    RG_CHECK_EQ_INT(rg_fx_from_double(0.25), 16384);
    RG_CHECK_EQ_INT(rg_fx_from_double(1.5), 98304);
    RG_CHECK_EQ_INT(rg_fx_from_double(0.1), 6554); /* 0.1 rounded to nearest */

    RG_CHECK_EQ_INT(rg_fx_round(rg_fx_from_double(2.4)), 2);
    RG_CHECK_EQ_INT(rg_fx_round(rg_fx_from_double(2.5)), 3);
    RG_CHECK_EQ_INT(rg_fx_round(rg_fx_from_double(-2.5)), -3);
    RG_CHECK_EQ_INT(rg_fx_round(rg_fx_from_double(3.5)), 4);
    RG_CHECK_EQ_INT(rg_fx_round(rg_fx_from_double(-0.4)), 0);
}

static void test_fixed_mul_div(void) {
    RG_CHECK_EQ_INT(rg_fx_mul(rg_fx_from_int(2), rg_fx_from_int(3)), rg_fx_from_int(6));
    RG_CHECK_EQ_INT(rg_fx_mul(rg_fx_from_double(0.5), rg_fx_from_double(0.5)),
                    rg_fx_from_double(0.25));

    /* Division by zero is defined as 0, never a trap. */
    RG_CHECK_EQ_INT(rg_fx_div(rg_fx_from_int(1), 0), 0);
    RG_CHECK_EQ_INT(rg_fx_mul_fx_div(rg_fx_from_int(1), rg_fx_from_int(1), 0), 0);

    RG_CHECK_FX_NEAR(rg_fx_div(rg_fx_from_int(1), rg_fx_from_int(3)), rg_fx_from_double(0.333333),
                     0.00002);

    /* Damage-style percentage: physical(100%) * power(50) / 100 = 50. */
    RG_CHECK_EQ_INT(rg_fx_mul_fx_div(rg_fx_from_int(100), rg_fx_from_int(50), rg_fx_from_int(100)),
                    rg_fx_from_int(50));

    /* Mitigation-style ratio: raw * divisor / denom. */
    RG_CHECK_EQ_INT(rg_fx_mul_fx_div(rg_fx_from_int(50), rg_fx_from_int(100), rg_fx_from_int(200)),
                    rg_fx_from_int(25));
}

static void test_fixed_rule_constants(void) {
    /* weak = x0.75, vulnerable = x1.25, affinity = x1.2 */
    RG_CHECK_EQ_INT(rg_fx_mul_int_div(rg_fx_from_int(100), 3, 4), rg_fx_from_int(75));
    RG_CHECK_EQ_INT(rg_fx_mul_int_div(rg_fx_from_int(100), 5, 4), rg_fx_from_int(125));
    RG_CHECK_EQ_INT(rg_fx_mul_int_div(rg_fx_from_int(100), 6, 5), rg_fx_from_int(120));
    RG_CHECK_EQ_INT(rg_fx_mul_int_div(rg_fx_from_int(15), 6, 5), rg_fx_from_int(18));
}

static void test_fixed_clamp(void) {
    RG_CHECK_EQ_INT(rg_fx_clamp(rg_fx_from_int(5), rg_fx_from_int(1), rg_fx_from_int(10)),
                    rg_fx_from_int(5));
    RG_CHECK_EQ_INT(rg_fx_clamp(rg_fx_from_int(0), rg_fx_from_int(1), rg_fx_from_int(10)),
                    rg_fx_from_int(1));
    RG_CHECK_EQ_INT(rg_fx_clamp(rg_fx_from_int(99), rg_fx_from_int(1), rg_fx_from_int(10)),
                    rg_fx_from_int(10));
}

int main(void) {
    RG_RUN(test_fixed_conversions);
    RG_RUN(test_fixed_mul_div);
    RG_RUN(test_fixed_rule_constants);
    RG_RUN(test_fixed_clamp);
    return rg_test_report();
}
