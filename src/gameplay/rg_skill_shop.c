#include "gameplay/rg_skill_shop.h"

static rg_skill_merge_result_t rg_merge_none(void) {
    rg_skill_merge_result_t result;
    result.merged = false;
    result.slot_i = -1;
    result.slot_j = -1;
    result.slot_k = -1;
    result.upgraded_skill = NULL;
    return result;
}

void rg_skill_shop_init(rg_skill_shop_t *shop, rg_player_t *player, rg_skill_pool_t *pool,
                        const rg_database_t *database, const rg_game_config_t *config) {
    if (shop == NULL) {
        return;
    }
    shop->player = player;
    shop->pool = pool;
    shop->database = database;
    shop->config = config;
    shop->skill_points = config != NULL ? config->shop_start_sp : 0;
    for (int i = 0; i < RG_SHOP_OFFER_COUNT; i++) {
        shop->offers[i] = NULL;
        shop->frozen[i] = false;
    }
}

int rg_skill_shop_active_offer_count(const rg_skill_shop_t *shop) {
    if (shop == NULL || shop->player == NULL || shop->player->level <= 2) {
        return 3;
    }
    if (shop->player->level <= 4) {
        return 4;
    }
    return RG_SHOP_OFFER_COUNT;
}

int rg_skill_shop_max_unlocked_tier(const rg_skill_shop_t *shop) {
    if (shop == NULL || shop->player == NULL || shop->player->level <= 1) {
        return 1;
    }
    if (shop->player->level <= 2) {
        return 2;
    }
    return 3;
}

bool rg_skill_shop_is_offer_slot_unlocked(const rg_skill_shop_t *shop, int slot_index) {
    return slot_index >= 0 && slot_index < rg_skill_shop_active_offer_count(shop);
}

int rg_skill_shop_matching_build_slots(const rg_skill_shop_t *shop,
                                       const rg_skill_def_t *offer_skill, int *out_slots,
                                       int max_slots) {
    if (shop == NULL || shop->player == NULL || offer_skill == NULL || offer_skill->level != 1 ||
        out_slots == NULL || max_slots <= 0) {
        return 0;
    }
    int unlocked_limit = rg_player_unlocked_build_slots(shop->player);
    int written = 0;
    for (int i = 0; i < unlocked_limit && written < max_slots; i++) {
        const rg_skill_def_t *skill = rg_player_get_skill(shop->player, i);
        if (skill != NULL && skill->id == offer_skill->id && skill->level == 1) {
            out_slots[written++] = i;
        }
    }
    return written;
}

bool rg_skill_shop_can_upgrade_with_offer(const rg_skill_shop_t *shop, int offer_index) {
    if (shop == NULL || !rg_skill_shop_is_offer_slot_unlocked(shop, offer_index)) {
        return false;
    }
    const rg_skill_def_t *offer_skill = shop->offers[offer_index];
    if (offer_skill == NULL || shop->config == NULL ||
        shop->skill_points < shop->config->shop_buy_cost) {
        return false;
    }
    int matches[RG_PLAYER_BUILD_SLOTS];
    return rg_skill_shop_matching_build_slots(shop, offer_skill, matches, RG_PLAYER_BUILD_SLOTS) ==
           2;
}

rg_skill_merge_result_t rg_skill_shop_buy_and_upgrade(rg_skill_shop_t *shop, int offer_index,
                                                      int target_slot) {
    rg_skill_merge_result_t result = rg_merge_none();
    if (shop == NULL || !rg_skill_shop_can_upgrade_with_offer(shop, offer_index)) {
        return result;
    }

    const rg_skill_def_t *offer_skill = shop->offers[offer_index];
    int matches[RG_PLAYER_BUILD_SLOTS];
    int match_count =
        rg_skill_shop_matching_build_slots(shop, offer_skill, matches, RG_PLAYER_BUILD_SLOTS);
    if (match_count != 2) {
        return result;
    }

    shop->skill_points -= shop->config->shop_buy_cost;
    shop->offers[offer_index] = NULL;
    shop->frozen[offer_index] = false;

    int slot_1 = matches[0];
    int slot_2 = matches[1];
    int upgraded_id = rg_skill_upgraded_id(offer_skill);
    const rg_skill_def_t *upgraded = rg_database_has_skill(shop->database, upgraded_id)
                                         ? rg_database_get_skill(shop->database, upgraded_id)
                                         : NULL;

    int final_slot = slot_1;
    if (target_slot >= 0 && rg_player_is_slot_unlocked(shop->player, target_slot)) {
        final_slot = target_slot;
    }

    rg_player_set_skill(shop->player, slot_1, NULL);
    rg_player_set_skill(shop->player, slot_2, NULL);
    rg_player_set_skill(shop->player, final_slot, upgraded);

    result.merged = true;
    result.slot_i = slot_1;
    result.slot_j = final_slot;
    result.slot_k = slot_2;
    result.upgraded_skill = upgraded;
    return result;
}

bool rg_skill_shop_buy(rg_skill_shop_t *shop, int offer_index, int build_index) {
    if (shop == NULL || offer_index < 0 || offer_index >= RG_SHOP_OFFER_COUNT || build_index < 0 ||
        build_index >= RG_PLAYER_BUILD_SLOTS) {
        return false;
    }
    if (!rg_skill_shop_is_offer_slot_unlocked(shop, offer_index)) {
        return false;
    }
    if (!rg_player_is_slot_unlocked(shop->player, build_index)) {
        return false;
    }

    const rg_skill_def_t *offer_skill = shop->offers[offer_index];
    if (offer_skill == NULL || shop->skill_points < shop->config->shop_buy_cost) {
        return false;
    }

    /* A purchase that merges is allowed even when the build is full. */
    if (rg_skill_shop_can_upgrade_with_offer(shop, offer_index)) {
        rg_skill_merge_result_t merge =
            rg_skill_shop_buy_and_upgrade(shop, offer_index, build_index);
        return merge.merged;
    }

    /* Otherwise the target slot must be empty: the player must sell first. */
    if (rg_player_get_skill(shop->player, build_index) != NULL) {
        return false;
    }

    rg_player_set_skill(shop->player, build_index, offer_skill);
    shop->offers[offer_index] = NULL;
    shop->frozen[offer_index] = false;
    shop->skill_points -= shop->config->shop_buy_cost;
    return true;
}

int rg_skill_shop_sell_value(const rg_skill_shop_t *shop, const rg_skill_def_t *skill) {
    if (shop == NULL || shop->config == NULL || skill == NULL) {
        return 0;
    }
    if (skill->level >= 2) {
        return 2;
    }
    return shop->config->shop_sell_gain;
}

bool rg_skill_shop_sell(rg_skill_shop_t *shop, int build_index) {
    if (shop == NULL || build_index < 0 || build_index >= RG_PLAYER_BUILD_SLOTS) {
        return false;
    }
    const rg_skill_def_t *skill = rg_player_get_skill(shop->player, build_index);
    if (skill == NULL) {
        return false;
    }

    rg_skill_pool_return_skill(shop->pool, skill->id);
    rg_player_set_skill(shop->player, build_index, NULL);
    shop->skill_points += rg_skill_shop_sell_value(shop, skill);
    return true;
}

bool rg_skill_shop_toggle_freeze(rg_skill_shop_t *shop, int offer_index) {
    if (shop == NULL || offer_index < 0 || offer_index >= RG_SHOP_OFFER_COUNT) {
        return false;
    }
    if (!rg_skill_shop_is_offer_slot_unlocked(shop, offer_index) ||
        shop->offers[offer_index] == NULL) {
        return false;
    }
    shop->frozen[offer_index] = !shop->frozen[offer_index];
    return true;
}

bool rg_skill_shop_is_frozen(const rg_skill_shop_t *shop, int offer_index) {
    if (shop == NULL || offer_index < 0 || offer_index >= RG_SHOP_OFFER_COUNT) {
        return false;
    }
    return shop->frozen[offer_index];
}

void rg_skill_shop_swap_offers(rg_skill_shop_t *shop, int slot_a, int slot_b) {
    if (shop == NULL || slot_a < 0 || slot_a >= RG_SHOP_OFFER_COUNT || slot_b < 0 ||
        slot_b >= RG_SHOP_OFFER_COUNT) {
        return;
    }
    if (!rg_skill_shop_is_offer_slot_unlocked(shop, slot_a) ||
        !rg_skill_shop_is_offer_slot_unlocked(shop, slot_b)) {
        return;
    }
    const rg_skill_def_t *temp = shop->offers[slot_a];
    shop->offers[slot_a] = shop->offers[slot_b];
    shop->offers[slot_b] = temp;
    bool temp_frozen = shop->frozen[slot_a];
    shop->frozen[slot_a] = shop->frozen[slot_b];
    shop->frozen[slot_b] = temp_frozen;
}

void rg_skill_shop_swap_build_slots(rg_skill_shop_t *shop, int slot_a, int slot_b) {
    if (shop == NULL || slot_a < 0 || slot_a >= RG_PLAYER_BUILD_SLOTS || slot_b < 0 ||
        slot_b >= RG_PLAYER_BUILD_SLOTS) {
        return;
    }
    if (!rg_player_is_slot_unlocked(shop->player, slot_a) ||
        !rg_player_is_slot_unlocked(shop->player, slot_b)) {
        return;
    }
    const rg_skill_def_t *temp = rg_player_get_skill(shop->player, slot_a);
    rg_player_set_skill(shop->player, slot_a, rg_player_get_skill(shop->player, slot_b));
    rg_player_set_skill(shop->player, slot_b, temp);
}

bool rg_skill_shop_move_build_to_offer(rg_skill_shop_t *shop, int build_slot, int offer_slot) {
    if (shop == NULL || build_slot < 0 || build_slot >= RG_PLAYER_BUILD_SLOTS || offer_slot < 0 ||
        offer_slot >= RG_SHOP_OFFER_COUNT) {
        return false;
    }
    if (!rg_player_is_slot_unlocked(shop->player, build_slot) ||
        !rg_skill_shop_is_offer_slot_unlocked(shop, offer_slot)) {
        return false;
    }
    if (shop->offers[offer_slot] == NULL && rg_player_get_skill(shop->player, build_slot) != NULL) {
        shop->offers[offer_slot] = rg_player_get_skill(shop->player, build_slot);
        rg_player_set_skill(shop->player, build_slot, NULL);
        return true;
    }
    return false;
}

rg_skill_merge_result_t rg_skill_shop_check_and_execute_merge(rg_skill_shop_t *shop) {
    rg_skill_merge_result_t result = rg_merge_none();
    if (shop == NULL || shop->player == NULL) {
        return result;
    }

    int unlocked_limit = rg_player_unlocked_build_slots(shop->player);
    for (int i = 0; i <= unlocked_limit - 3; i++) {
        for (int j = i + 1; j <= unlocked_limit - 2; j++) {
            for (int k = j + 1; k <= unlocked_limit - 1; k++) {
                const rg_skill_def_t *skill_1 = rg_player_get_skill(shop->player, i);
                const rg_skill_def_t *skill_2 = rg_player_get_skill(shop->player, j);
                const rg_skill_def_t *skill_3 = rg_player_get_skill(shop->player, k);
                if (skill_1 != NULL && skill_2 != NULL && skill_3 != NULL && skill_1->level == 1 &&
                    skill_1->id == skill_2->id && skill_2->id == skill_3->id) {
                    result.merged = true;
                    result.slot_i = i;
                    result.slot_j = j;
                    result.slot_k = k;

                    rg_player_set_skill(shop->player, i, NULL);
                    rg_player_set_skill(shop->player, k, NULL);

                    int upgraded_id = rg_skill_upgraded_id(skill_2);
                    if (rg_database_has_skill(shop->database, upgraded_id)) {
                        const rg_skill_def_t *upgraded =
                            rg_database_get_skill(shop->database, upgraded_id);
                        rg_player_set_skill(shop->player, j, upgraded);
                        result.upgraded_skill = upgraded;
                    }
                    return result;
                }
            }
        }
    }
    return result;
}

void rg_skill_shop_populate_offers(rg_skill_shop_t *shop, rg_rng_t *rng) {
    if (shop == NULL) {
        return;
    }
    int active_count = rg_skill_shop_active_offer_count(shop);

    /* Return unfrozen offers to the pool; preserve frozen offers in place. */
    for (int i = 0; i < RG_SHOP_OFFER_COUNT; i++) {
        if (shop->frozen[i] && shop->offers[i] != NULL && i < active_count) {
            continue;
        }
        if (shop->offers[i] != NULL) {
            rg_skill_pool_return_skill(shop->pool, shop->offers[i]->id);
            shop->offers[i] = NULL;
        }
        shop->frozen[i] = false;
    }

    int max_tier = rg_skill_shop_max_unlocked_tier(shop);
    int starter_id = shop->player != NULL ? shop->player->initial_skill_id : -1;

    for (int i = 0; i < active_count; i++) {
        if (shop->offers[i] == NULL) {
            int skill_id = rg_skill_pool_draw_random_with_tier(shop->pool, rng, shop->database,
                                                               max_tier, starter_id);
            shop->offers[i] =
                skill_id != -1 ? rg_database_get_skill(shop->database, skill_id) : NULL;
        }
    }
}

bool rg_skill_shop_refresh(rg_skill_shop_t *shop, rg_rng_t *rng) {
    if (shop == NULL || shop->config == NULL ||
        shop->skill_points < shop->config->shop_refresh_cost) {
        return false;
    }
    shop->skill_points -= shop->config->shop_refresh_cost;
    rg_skill_shop_populate_offers(shop, rng);
    return true;
}
