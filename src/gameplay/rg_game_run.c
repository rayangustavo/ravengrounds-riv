#include "gameplay/rg_game_run.h"

#include <string.h>

#include "gameplay/rg_armor_gen.h"

/* Fisher-Yates downward, mirroring the original `_shuffle_array`. */
static void rg_shuffle_ints(rg_rng_t *rng, int *values, int count) {
    for (int i = count - 1; i > 0; i--) {
        int j = rg_rng_range(rng, 0, i);
        int temp = values[i];
        values[i] = values[j];
        values[j] = temp;
    }
}

void rg_game_run_start(rg_game_run_t *run, const rg_database_t *database, int class_id,
                       uint64_t seed, const char *race_id) {
    if (run == NULL || database == NULL) {
        return;
    }
    run->database = database;
    run->config = &database->config;
    rg_rng_seed(&run->rng, seed);

    if (class_id >= 0 && class_id < rg_database_class_count(database)) {
        rg_player_create(&run->player, rg_database_get_class(database, class_id), database,
                         &run->rng);
    } else {
        rg_player_create_novice(&run->player, database, &run->rng, race_id);
    }

    rg_skill_pool_create_default(&run->pool, database);
    rg_skill_shop_init(&run->shop, &run->player, &run->pool, database, run->config);
    if (strcmp(run->player.race_id, "human") == 0) {
        run->shop.skill_points += 2;
    }
    rg_skill_shop_populate_offers(&run->shop, &run->rng);

    rg_enemy_create(&run->enemy, &run->rng, 1, run->config, database);

    run->rounds_won = 0;
    run->current_round = 1;
    run->lives = RG_GAME_RUN_START_LIVES;
    run->max_lives = RG_GAME_RUN_START_LIVES;
    run->target_wins = RG_GAME_RUN_TARGET_WINS;
    for (int i = 0; i < RG_MAX_CLASSES; i++) {
        run->class_casts[i] = 0;
    }
    run->armor_choice_count = 0;
    run->selected_armor_index = 0;
}

void rg_game_run_start_novice(rg_game_run_t *run, const rg_database_t *database, uint64_t seed,
                              const char *race_id) {
    rg_game_run_start(run, database, -1, seed, race_id);
}

void rg_game_run_record_skill_cast(rg_game_run_t *run, int class_id) {
    if (run != NULL && class_id >= 0 && class_id < RG_MAX_CLASSES) {
        run->class_casts[class_id]++;
    }
}

int rg_game_run_class_cast_count(const rg_game_run_t *run, int class_id) {
    if (run == NULL || class_id < 0 || class_id >= RG_MAX_CLASSES) {
        return 0;
    }
    return run->class_casts[class_id];
}

void rg_game_run_prepare_battle(rg_game_run_t *run, rg_battle_t *battle) {
    if (run == NULL || battle == NULL) {
        return;
    }
    rg_stats_restore_hp_and_mp(&run->player.stats);
    rg_stats_restore_hp_and_mp(&run->enemy.stats);
    rg_battle_init(battle, &run->player, &run->enemy, run->config);
    rg_battle_seed(battle, (uint64_t)rg_rng_rand_u32(&run->rng));
}

static void rg_game_run_spawn_next_enemy(rg_game_run_t *run) {
    if (run->rounds_won == run->target_wins - 1) {
        rg_enemy_create_boss(&run->enemy, &run->rng, run->current_round, run->config,
                             run->database);
    } else {
        rg_enemy_create(&run->enemy, &run->rng, run->current_round, run->config, run->database);
    }
}

void rg_game_run_on_battle_won(rg_game_run_t *run) {
    if (run == NULL) {
        return;
    }
    run->rounds_won += 1;
    run->current_round += 1;
    rg_player_level_up(&run->player, run->config);
    rg_game_run_spawn_next_enemy(run);
    run->shop.skill_points = run->config->shop_start_sp;
    if (strcmp(run->player.race_id, "human") == 0) {
        run->shop.skill_points += 1;
    }
    rg_skill_shop_populate_offers(&run->shop, &run->rng);
}

void rg_game_run_on_battle_lost(rg_game_run_t *run) {
    if (run == NULL) {
        return;
    }
    run->lives = run->lives > 0 ? run->lives - 1 : 0;
    run->current_round += 1;
    rg_game_run_spawn_next_enemy(run);
    run->shop.skill_points = run->config->shop_start_sp;
    rg_skill_shop_populate_offers(&run->shop, &run->rng);
}

bool rg_game_run_is_over(const rg_game_run_t *run) { return run != NULL && run->lives <= 0; }

bool rg_game_run_is_completed(const rg_game_run_t *run) {
    return run != NULL && run->rounds_won >= run->target_wins;
}

bool rg_game_run_should_draft_class(const rg_game_run_t *run) {
    if (run == NULL || rg_game_run_is_over(run) || rg_game_run_is_completed(run)) {
        return false;
    }
    if (run->current_round == 3 && run->player.active_class_count == 0) {
        return true;
    }
    if (run->current_round == 6 && run->player.active_class_count == 1) {
        return true;
    }
    return false;
}

int rg_game_run_roll_class_draft_choices(rg_game_run_t *run, int *out_class_ids, int max_ids) {
    if (run == NULL || out_class_ids == NULL || max_ids <= 0) {
        return 0;
    }

    int eligible[RG_MAX_CLASSES];
    int eligible_count = 0;
    int total_classes = rg_database_class_count(run->database);
    for (int i = 0; i < total_classes && eligible_count < RG_MAX_CLASSES; i++) {
        if (!rg_player_has_class_affinity(&run->player, i)) {
            eligible[eligible_count++] = i;
        }
    }

    if (eligible_count <= 3) {
        int written = 0;
        for (int i = 0; i < eligible_count && written < max_ids; i++) {
            out_class_ids[written++] = eligible[i];
        }
        return written;
    }

    /* The most-cast eligible class gets a 50% chance of appearing. */
    int top_class_id = eligible[0];
    int max_casts = -1;
    for (int i = 0; i < eligible_count; i++) {
        int casts = rg_game_run_class_cast_count(run, eligible[i]);
        if (casts > max_casts) {
            max_casts = casts;
            top_class_id = eligible[i];
        }
    }

    int chosen[3];
    int chosen_count = 0;
    bool roll_coin = rg_rng_coin(&run->rng);

    int others[RG_MAX_CLASSES];
    int others_count = 0;
    for (int i = 0; i < eligible_count; i++) {
        if (eligible[i] != top_class_id) {
            others[others_count++] = eligible[i];
        }
    }

    if (roll_coin) {
        chosen[chosen_count++] = top_class_id;
        rg_shuffle_ints(&run->rng, others, others_count);
        chosen[chosen_count++] = others[0];
        chosen[chosen_count++] = others[1];
    } else {
        rg_shuffle_ints(&run->rng, others, others_count);
        for (int k = 0; k < 3; k++) {
            chosen[chosen_count++] = others[k];
        }
    }

    rg_shuffle_ints(&run->rng, chosen, chosen_count);

    int written = 0;
    for (int i = 0; i < chosen_count && written < max_ids; i++) {
        out_class_ids[written++] = chosen[i];
    }
    return written;
}

void rg_game_run_select_drafted_class(rg_game_run_t *run, int class_id) {
    if (run == NULL) {
        return;
    }
    const rg_class_def_t *definition = rg_database_get_class(run->database, class_id);
    if (definition != NULL) {
        rg_player_apply_class(&run->player, definition);
    }
}

int rg_game_run_generate_armor_reward(rg_game_run_t *run) {
    if (run == NULL) {
        return 0;
    }
    run->armor_choice_count =
        rg_armor_gen_roll_choices(&run->rng, run->player.level, RG_GAME_RUN_ARMOR_CHOICES,
                                  run->armor_choices, RG_GAME_RUN_ARMOR_CHOICES);
    run->selected_armor_index = 0;
    return run->armor_choice_count;
}

rg_armor_opt_t rg_game_run_confirm_armor_reward(rg_game_run_t *run, int index) {
    if (run == NULL || index < 0 || index >= run->armor_choice_count) {
        return rg_armor_opt_none();
    }
    rg_armor_t chosen = run->armor_choices[index];
    rg_armor_opt_t replaced = rg_player_equip(&run->player, &chosen);
    if (replaced.present) {
        rg_player_add_to_bag(&run->player, &replaced.item);
    }
    run->armor_choice_count = 0;
    run->selected_armor_index = 0;
    return (rg_armor_opt_t){true, chosen};
}
