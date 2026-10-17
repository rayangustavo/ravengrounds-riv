#include "gameplay/rg_rng.h"

#include <stdlib.h>

/* PCG32 constants, identical to Godot's thirdparty/misc/pcg.{h,cpp}. */
#define RG_RNG_PCG_MULT 6364136223846793005ULL
/* Godot's PCG_DEFAULT_INC_64, used as the stream selector (`initseq`). */
#define RG_RNG_DEFAULT_INC 1442695040888963407ULL

void rg_rng_seed(rg_rng_t *rng, uint64_t seed) {
    if (rng == NULL) {
        return;
    }
    /* Mirrors pcg32_srandom_r(&pcg, seed, PCG_DEFAULT_INC_64). */
    rng->state = 0;
    rng->inc = (RG_RNG_DEFAULT_INC << 1u) | 1u;
    rg_rng_rand_u32(rng);
    rng->state += seed;
    rg_rng_rand_u32(rng);
}

uint32_t rg_rng_rand_u32(rg_rng_t *rng) {
    uint64_t old_state = rng->state;
    rng->state = old_state * RG_RNG_PCG_MULT + (rng->inc | 1u);
    /* XSH-RR output function, using the previous state. */
    uint32_t xorshifted = (uint32_t)(((old_state >> 18u) ^ old_state) >> 27u);
    uint32_t rot = (uint32_t)(old_state >> 59u);
    return (xorshifted >> rot) | (xorshifted << ((-rot) & 31u));
}

/* Uniform draw below `bound` (> 0) via rejection sampling: mirrors
 * pcg32_boundedrand_r. */
static uint32_t rg_rng_bounded(rg_rng_t *rng, uint32_t bound) {
    uint32_t threshold = (uint32_t)(-bound) % bound;
    for (;;) {
        uint32_t r = rg_rng_rand_u32(rng);
        if (r >= threshold) {
            return r % bound;
        }
    }
}

int rg_rng_range(rg_rng_t *rng, int from, int to) {
    if (rng == NULL || from == to) {
        return from;
    }
    /* Mirrors RandomPCG::random(int, int): rand(|from - to| + 1) + MIN(from, to). */
    uint32_t bound = (uint32_t)abs(from - to) + 1u;
    int lo = from < to ? from : to;
    return (int)rg_rng_bounded(rng, bound) + lo;
}
