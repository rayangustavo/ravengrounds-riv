#ifndef RG_ARMOR_GEN_H
#define RG_ARMOR_GEN_H

#include "gameplay/rg_armor.h"
#include "gameplay/rg_rng.h"

/*
 * Deterministic procedural generator for armour pieces, mirroring the original
 * `ArmorGenerator`. Randomness is drawn from the caller's seeded PRNG so a run
 * stays a pure function of its inputs.
 */

/* Rolls one piece for `slot` at `level`, drawing all values from `rng`.
 * Writes the result to `out` (must not be NULL). Draw order and ranges mirror
 * the original exactly. */
void rg_armor_gen_roll(rg_rng_t *rng, int level, rg_armor_slot_t slot, rg_armor_t *out);

#endif /* RG_ARMOR_GEN_H */
