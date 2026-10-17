#include "gameplay/rg_skill_pool.h"

/* Index of `skill_id` in the pool, or -1 when untracked. */
static int rg_skill_pool_index_of(const rg_skill_pool_t *pool, int skill_id) {
    if (pool == NULL) {
        return -1;
    }
    for (int i = 0; i < pool->entry_count; i++) {
        if (pool->skill_ids[i] == skill_id) {
            return i;
        }
    }
    return -1;
}

/* Decrements the tracked count of `skill_id` (no-op when untracked). */
static void rg_skill_pool_decrement(rg_skill_pool_t *pool, int skill_id) {
    int index = rg_skill_pool_index_of(pool, skill_id);
    if (index >= 0) {
        pool->counts[index]--;
    }
}

void rg_skill_pool_create_default(rg_skill_pool_t *pool, const rg_database_t *database) {
    if (pool == NULL) {
        return;
    }
    pool->entry_count = 0;
    if (database == NULL) {
        return;
    }
    int base_count = rg_database_base_skill_count(database);
    const int *base_ids = rg_database_base_skill_ids(database);
    for (int i = 0; i < base_count && pool->entry_count < RG_MAX_SKILLS; i++) {
        const rg_skill_def_t *definition = rg_database_get_skill(database, base_ids[i]);
        pool->skill_ids[pool->entry_count] = base_ids[i];
        pool->counts[pool->entry_count] = definition != NULL ? definition->pool_copies : 0;
        pool->entry_count++;
    }
}

int rg_skill_pool_available_count(const rg_skill_pool_t *pool, int skill_id) {
    int index = rg_skill_pool_index_of(pool, skill_id);
    return index >= 0 ? pool->counts[index] : 0;
}

bool rg_skill_pool_has_available(const rg_skill_pool_t *pool, int skill_id) {
    return rg_skill_pool_available_count(pool, skill_id) > 0;
}

int rg_skill_pool_available_ids(const rg_skill_pool_t *pool, int *out, int max_ids) {
    if (pool == NULL || out == NULL || max_ids <= 0) {
        return 0;
    }
    /* Entries are stored in ascending id order, so a filtered pass stays sorted. */
    int written = 0;
    for (int i = 0; i < pool->entry_count && written < max_ids; i++) {
        if (pool->counts[i] > 0) {
            out[written++] = pool->skill_ids[i];
        }
    }
    return written;
}

int rg_skill_pool_draw_random(rg_skill_pool_t *pool, rg_rng_t *rng) {
    if (pool == NULL) {
        return -1;
    }
    int available[RG_MAX_SKILLS];
    int available_count = rg_skill_pool_available_ids(pool, available, RG_MAX_SKILLS);
    if (available_count == 0) {
        return -1;
    }
    int picked_id = available[rg_rng_range(rng, 0, available_count - 1)];
    rg_skill_pool_decrement(pool, picked_id);
    return picked_id;
}

int rg_skill_pool_draw_random_with_tier(rg_skill_pool_t *pool, rg_rng_t *rng,
                                        const rg_database_t *database, int max_tier,
                                        int always_allow_id) {
    if (pool == NULL) {
        return -1;
    }
    int available[RG_MAX_SKILLS];
    int available_count = rg_skill_pool_available_ids(pool, available, RG_MAX_SKILLS);

    int candidates[RG_MAX_SKILLS];
    int candidate_count = 0;
    for (int i = 0; i < available_count; i++) {
        const rg_skill_def_t *definition = rg_database_get_skill(database, available[i]);
        if (definition != NULL) {
            if (definition->tier <= max_tier || available[i] == always_allow_id) {
                candidates[candidate_count++] = available[i];
            }
        }
    }

    if (candidate_count == 0) {
        /* Fall back to any available id, mirroring the original. */
        for (int i = 0; i < available_count; i++) {
            candidates[candidate_count++] = available[i];
        }
    }

    if (candidate_count == 0) {
        return -1;
    }

    int picked_id = candidates[rg_rng_range(rng, 0, candidate_count - 1)];
    rg_skill_pool_decrement(pool, picked_id);
    return picked_id;
}

void rg_skill_pool_return_skill(rg_skill_pool_t *pool, int skill_id) {
    int index = rg_skill_pool_index_of(pool, skill_id);
    if (index >= 0) {
        pool->counts[index]++;
    }
}

void rg_skill_pool_return_skills(rg_skill_pool_t *pool, const int *skill_ids, int count) {
    if (pool == NULL || skill_ids == NULL) {
        return;
    }
    for (int i = 0; i < count; i++) {
        rg_skill_pool_return_skill(pool, skill_ids[i]);
    }
}

int rg_skill_pool_total_available(const rg_skill_pool_t *pool) {
    if (pool == NULL) {
        return 0;
    }
    int total = 0;
    for (int i = 0; i < pool->entry_count; i++) {
        total += pool->counts[i];
    }
    return total;
}
