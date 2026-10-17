#ifndef RG_RNG_H
#define RG_RNG_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Seeded PCG32 PRNG, bit-for-bit compatible with Godot's
 * `RandomNumberGenerator` (used by the original for enemy/armour generation).
 *
 * This is a pure C99 utility with no allocation and no global state: the caller
 * owns the state, which keeps runs a pure function of their inputs. It must
 * never be seeded from wall-clock or environment data.
 */

typedef struct {
    uint64_t state;
    uint64_t inc;
} rg_rng_t;

/* Re-seeds `rng`. Mirrors `RandomPCG::seed` with Godot's default increment. */
void rg_rng_seed(rg_rng_t *rng, uint64_t seed);

/* Next raw 32-bit output. Mirrors `pcg32_random_r`. */
uint32_t rg_rng_rand_u32(rg_rng_t *rng);

/* Uniform integer in [from, to] (inclusive). Mirrors `randi_range`, including
 * its bounded (rejection-sampled) draw, so streams match Godot exactly. */
int rg_rng_range(rg_rng_t *rng, int from, int to);

/* Mirrors Godot's `randf() < 0.5`, consuming the same two 32-bit draws (or one
 * when the first is zero, where `randf()` short-circuits to 0.0). Godot builds
 * the float from a leading-zero exponent and a significand, which reduces to an
 * exact integer comparison against 0.5 — no floating point enters the decision.
 * Validated against Godot by the `randf` fixture section. */
bool rg_rng_coin(rg_rng_t *rng);

#endif /* RG_RNG_H */
