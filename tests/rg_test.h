#ifndef RG_TEST_H
#define RG_TEST_H

/*
 * Tiny zero-dependency test framework for the native (host) test suite.
 *
 * The pure layers (src/core, src/gameplay) avoid `riv.h`, so they can be
 * compiled and exercised on any machine with a C compiler — no RIV toolchain
 * required. This header provides just enough to assert and report.
 */

#include <stdio.h>

static int rg_test_failures = 0;
static int rg_test_checks = 0;

#define RG_CHECK(cond)                                                                             \
    do {                                                                                           \
        rg_test_checks++;                                                                          \
        if (!(cond)) {                                                                             \
            rg_test_failures++;                                                                    \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                      \
        }                                                                                          \
    } while (0)

#define RG_CHECK_EQ_INT(a, b)                                                                      \
    do {                                                                                           \
        long long rg_a = (long long)(a);                                                           \
        long long rg_b = (long long)(b);                                                           \
        rg_test_checks++;                                                                          \
        if (rg_a != rg_b) {                                                                        \
            rg_test_failures++;                                                                    \
            fprintf(stderr, "  FAIL %s:%d: %s == %s (%lld != %lld)\n", __FILE__, __LINE__, #a, #b, \
                    rg_a, rg_b);                                                                   \
        }                                                                                          \
    } while (0)

/* Approximate floating-point comparison, for asserting fixed-point results
 * against the Godot original's doubles (see ADR-0005). */
#define RG_CHECK_NEAR(a, b, tol)                                                                   \
    do {                                                                                           \
        double rg_n_diff = (double)(a) - (double)(b);                                              \
        if (rg_n_diff < 0.0) {                                                                     \
            rg_n_diff = -rg_n_diff;                                                                \
        }                                                                                          \
        rg_test_checks++;                                                                          \
        if (rg_n_diff > (double)(tol)) {                                                           \
            rg_test_failures++;                                                                    \
            fprintf(stderr, "  FAIL %s:%d: %s ~ %s (%.6f != %.6f)\n", __FILE__, __LINE__, #a, #b,  \
                    (double)(a), (double)(b));                                                     \
        }                                                                                          \
    } while (0)

#define RG_CHECK_STR_EQ(a, b)                                                                      \
    do {                                                                                           \
        rg_test_checks++;                                                                          \
        const char *rg_sa = (a);                                                                   \
        const char *rg_sb = (b);                                                                   \
        if (rg_sa == NULL || rg_sb == NULL || __builtin_strcmp(rg_sa, rg_sb) != 0) {               \
            rg_test_failures++;                                                                    \
            fprintf(stderr, "  FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__,                \
                    rg_sa ? rg_sa : "(null)", rg_sb ? rg_sb : "(null)");                           \
        }                                                                                          \
    } while (0)

#define RG_RUN(fn)                                                                                 \
    do {                                                                                           \
        printf("- %s\n", #fn);                                                                     \
        fn();                                                                                      \
    } while (0)

/* Returns the process exit code: 0 on success, 1 on any failure. */
static int rg_test_report(void) {
    printf("%d checks, %d failures\n", rg_test_checks, rg_test_failures);
    return rg_test_failures == 0 ? 0 : 1;
}

#endif /* RG_TEST_H */
