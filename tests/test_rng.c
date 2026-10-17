#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_rng.h"
#include "tests/rg_fixture.h"
#include "tests/rg_test.h"

/* Replays the Godot-generated stream: same seed must yield the same draws,
 * including `randi_range`'s rejection sampling. If this passes, enemy and
 * armour generation are reproducible 1:1 with the original. */
static void test_rng_matches_godot_stream(void) {
    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/rng_stream.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_rng_t rng;
    bool active = false;
    int current_seed = 0;
    int current_a = 0;
    int current_b = 0;
    char current_kind[16] = "";

    int rows = 0;
    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK_EQ_INT(count, 6);
        if (count != 6) {
            break;
        }

        int seed = atoi(cells[0]);
        const char *kind = cells[1];
        int a = atoi(cells[2]);
        int b = atoi(cells[3]);
        uint32_t expected = (uint32_t)strtoul(cells[5], NULL, 10);

        bool new_block = !active || seed != current_seed || a != current_a || b != current_b ||
                         strcmp(kind, current_kind) != 0;
        if (new_block) {
            rg_rng_seed(&rng, (uint64_t)seed);
            active = true;
            current_seed = seed;
            current_a = a;
            current_b = b;
            strncpy(current_kind, kind, sizeof(current_kind) - 1);
            current_kind[sizeof(current_kind) - 1] = '\0';
        }

        uint32_t got = (strcmp(kind, "randi") == 0) ? rg_rng_rand_u32(&rng)
                                                    : (uint32_t)rg_rng_range(&rng, a, b);
        RG_CHECK_EQ_INT((long long)got, (long long)expected);
        rows++;
    }

    RG_CHECK(rows > 0);
    rg_fixture_free(&fixture);
}

/* The integer coin must match Godot's `randf() < 0.5` and consume the same
 * draws. Each fixture row pairs the coin with the following `randi()`, so a
 * stream that stays aligned can only be produced by an equal draw count. */
static void test_rng_coin_matches_godot_randf(void) {
    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/randf.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_rng_t rng;
    bool active = false;
    int current_seed = -1;
    int rows = 0;
    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK(count >= 4);
        if (count < 4) {
            break;
        }
        int seed = atoi(cells[0]);
        int expected_coin = atoi(cells[2]);
        uint32_t expected_next = (uint32_t)strtoul(cells[3], NULL, 10);

        if (!active || seed != current_seed) {
            rg_rng_seed(&rng, (uint64_t)seed);
            active = true;
            current_seed = seed;
        }

        RG_CHECK_EQ_INT(rg_rng_coin(&rng) ? 1 : 0, expected_coin);
        RG_CHECK_EQ_INT((long long)rg_rng_rand_u32(&rng), (long long)expected_next);
        rows++;
    }

    RG_CHECK(rows > 0);
    rg_fixture_free(&fixture);
}

/* Godot's `randf()` short-circuits to 0.0 (one draw) when the first draw is
 * zero; the coin must mirror that draw count so later draws stay aligned. */
static void test_rng_coin_zero_first_draw_consumes_one(void) {
    rg_rng_t coin;
    coin.state = 0;
    coin.inc = 1;
    rg_rng_t reference = coin;

    RG_CHECK(rg_rng_coin(&coin));
    RG_CHECK_EQ_INT(rg_rng_rand_u32(&reference), 0); /* first draw is zero */
    RG_CHECK_EQ_INT((long long)rg_rng_rand_u32(&coin),
                    (long long)rg_rng_rand_u32(&reference)); /* exactly one draw used */
}

/* The same seed restarts the exact same stream; different seeds diverge. */
static void test_rng_is_deterministic(void) {
    rg_rng_t a;
    rg_rng_t b;
    rg_rng_t c;

    rg_rng_seed(&a, 1234);
    rg_rng_seed(&b, 1234);
    rg_rng_seed(&c, 1235);

    bool diverged = false;
    for (int i = 0; i < 64; i++) {
        uint32_t va = rg_rng_rand_u32(&a);
        uint32_t vb = rg_rng_rand_u32(&b);
        uint32_t vc = rg_rng_rand_u32(&c);
        RG_CHECK_EQ_INT((long long)va, (long long)vb);
        if (va != vc) {
            diverged = true;
        }
    }
    RG_CHECK(diverged);
}

/* Bounds are inclusive and never exceeded, including degenerate and inverted
 * ranges. */
static void test_rng_range_inclusive_and_bounded(void) {
    rg_rng_t rng;
    rg_rng_seed(&rng, 7);

    RG_CHECK_EQ_INT(rg_rng_range(&rng, 5, 5), 5);

    for (int i = 0; i < 2000; i++) {
        int v = rg_rng_range(&rng, 1, 8);
        RG_CHECK(v >= 1 && v <= 8);
        int w = rg_rng_range(&rng, 0, 1);
        RG_CHECK(w >= 0 && w <= 1);
        int inverted = rg_rng_range(&rng, 4, 2);
        RG_CHECK(inverted >= 2 && inverted <= 4);
    }
}

int main(void) {
    RG_RUN(test_rng_matches_godot_stream);
    RG_RUN(test_rng_coin_matches_godot_randf);
    RG_RUN(test_rng_coin_zero_first_draw_consumes_one);
    RG_RUN(test_rng_is_deterministic);
    RG_RUN(test_rng_range_inclusive_and_bounded);
    return rg_test_report();
}
