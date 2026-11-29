#ifndef RG_SKILL_SHOP_H
#define RG_SKILL_SHOP_H

#include <stdbool.h>

#include "core/rg_config.h"
#include "core/rg_database.h"
#include "gameplay/rg_player.h"
#include "gameplay/rg_rng.h"
#include "gameplay/rg_skill_pool.h"

/*
 * The shop: offers, buying and selling, refreshing and 3-into-1 merging.
 * Mirrors the original `SkillShop`.
 *
 * The shop borrows the player, pool, database and config (none are copied); all
 * four must outlive it. Offer slots hold pointers into the immutable database,
 * where NULL is an empty/locked slot.
 *
 * Out-of-range slot indices are rejected (returning false / doing nothing)
 * rather than asserting, so a malformed intent can never abort a run.
 */

#define RG_SHOP_OFFER_COUNT 5

/* Result of a 3-into-1 merge, mirroring `SkillShop.MergeResult`. */
typedef struct {
    bool merged;
    int slot_i;
    int slot_j;
    int slot_k;
    const rg_skill_def_t *upgraded_skill;
} rg_skill_merge_result_t;

typedef struct {
    rg_player_t *player;
    rg_skill_pool_t *pool;
    const rg_database_t *database;
    const rg_game_config_t *config;
    int skill_points;
    const rg_skill_def_t *offers[RG_SHOP_OFFER_COUNT];
    bool frozen[RG_SHOP_OFFER_COUNT];
} rg_skill_shop_t;

/* Wires up the shop. `skill_points` starts at `config->shop_start_sp`. */
void rg_skill_shop_init(rg_skill_shop_t *shop, rg_player_t *player, rg_skill_pool_t *pool,
                        const rg_database_t *database, const rg_game_config_t *config);

/* Level 1-2: 3 slots. Level 3-4: 4 slots. Level 5+: 5 slots. */
int rg_skill_shop_active_offer_count(const rg_skill_shop_t *shop);

/* Level 1: tier 1. Level 2: tier 2. Level 3+: tier 3. */
int rg_skill_shop_max_unlocked_tier(const rg_skill_shop_t *shop);

bool rg_skill_shop_is_offer_slot_unlocked(const rg_skill_shop_t *shop, int slot_index);

/* Returns unbought offers to the pool, then draws fresh ones. No SP cost. */
void rg_skill_shop_populate_offers(rg_skill_shop_t *shop, rg_rng_t *rng);

/* Pays the refresh cost and redraws. Returns false when SP is insufficient. */
bool rg_skill_shop_refresh(rg_skill_shop_t *shop, rg_rng_t *rng);

/* Writes the unlocked build slots holding a level-1 copy of `offer_skill` to
 * `out_slots` (at most `max_slots`), returning how many. */
int rg_skill_shop_matching_build_slots(const rg_skill_shop_t *shop,
                                       const rg_skill_def_t *offer_skill, int *out_slots,
                                       int max_slots);

/* True when buying `offer_index` would merge three level-1 copies. */
bool rg_skill_shop_can_upgrade_with_offer(const rg_skill_shop_t *shop, int offer_index);

/* Buys the third matching copy and merges. The upgraded skill goes to
 * `target_slot` when it is unlocked, otherwise to the first matching slot. */
rg_skill_merge_result_t rg_skill_shop_buy_and_upgrade(rg_skill_shop_t *shop, int offer_index,
                                                      int target_slot);

/* Buys `offer_index` into `build_index`, merging instead when this is the third
 * matching copy. Returns false when the intent is invalid or unaffordable. */
bool rg_skill_shop_buy(rg_skill_shop_t *shop, int offer_index, int build_index);

/* Returns the SP gained from selling `skill` (2 SP for level >= 2, else
 * `shop->config->shop_sell_gain`). */
int rg_skill_shop_sell_value(const rg_skill_shop_t *shop, const rg_skill_def_t *skill);

/* Sells the skill in `build_index`: returns a copy to the pool and grants SP. */
bool rg_skill_shop_sell(rg_skill_shop_t *shop, int build_index);

/* Toggles freeze on a non-empty, unlocked offer slot. Returns false if invalid. */
bool rg_skill_shop_toggle_freeze(rg_skill_shop_t *shop, int offer_index);

/* Returns true if `offer_index` is valid and currently frozen. */
bool rg_skill_shop_is_frozen(const rg_skill_shop_t *shop, int offer_index);

void rg_skill_shop_swap_offers(rg_skill_shop_t *shop, int slot_a, int slot_b);
void rg_skill_shop_swap_build_slots(rg_skill_shop_t *shop, int slot_a, int slot_b);

/* Moves a build skill into an empty, unlocked offer slot. */
bool rg_skill_shop_move_build_to_offer(rg_skill_shop_t *shop, int build_slot, int offer_slot);

/* Scans the build for three identical level-1 skills and merges them. */
rg_skill_merge_result_t rg_skill_shop_check_and_execute_merge(rg_skill_shop_t *shop);

#endif /* RG_SKILL_SHOP_H */
