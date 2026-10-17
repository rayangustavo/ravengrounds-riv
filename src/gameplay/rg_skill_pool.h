#ifndef RG_SKILL_POOL_H
#define RG_SKILL_POOL_H

#include <stdbool.h>

#include "core/rg_database.h"
#include "gameplay/rg_rng.h"

/*
 * The mutable pool of available skill copies during a run. Mirrors the original
 * `SkillPool`.
 *
 * Only base skills (level 1) are tracked; upgraded skills never return to the
 * pool. Copies are drawn and returned by skill id. Entries mirror the database's
 * ascending base-skill order, so listing them is already sorted. Randomness
 * comes only from the caller's seeded PRNG.
 */

typedef struct {
    int skill_ids[RG_MAX_SKILLS];
    int counts[RG_MAX_SKILLS];
    int entry_count;
} rg_skill_pool_t;

/* Seeds the pool with each base skill's `pool_copies` from the database. */
void rg_skill_pool_create_default(rg_skill_pool_t *pool, const rg_database_t *database);

int rg_skill_pool_available_count(const rg_skill_pool_t *pool, int skill_id);
bool rg_skill_pool_has_available(const rg_skill_pool_t *pool, int skill_id);

/* Writes the available skill ids in ascending order to `out` (at most
 * `max_ids`), returning how many were written. */
int rg_skill_pool_available_ids(const rg_skill_pool_t *pool, int *out, int max_ids);

/* Picks a random available skill id, decrements its count and returns it.
 * Returns -1 when nothing is available. */
int rg_skill_pool_draw_random(rg_skill_pool_t *pool, rg_rng_t *rng);

/* Picks a random available skill id whose tier is <= `max_tier`, or equal to
 * `always_allow_id` (e.g. the player's starter skill). Falls back to any
 * available id when no candidate matches; returns -1 when nothing is
 * available. Decrements the drawn skill's count. */
int rg_skill_pool_draw_random_with_tier(rg_skill_pool_t *pool, rg_rng_t *rng,
                                        const rg_database_t *database, int max_tier,
                                        int always_allow_id);

/* Returns a skill to the pool if it is tracked. */
void rg_skill_pool_return_skill(rg_skill_pool_t *pool, int skill_id);
void rg_skill_pool_return_skills(rg_skill_pool_t *pool, const int *skill_ids, int count);

int rg_skill_pool_total_available(const rg_skill_pool_t *pool);

#endif /* RG_SKILL_POOL_H */
