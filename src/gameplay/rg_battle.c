#include "gameplay/rg_battle.h"

#include <stdio.h>
#include <string.h>

#include "gameplay/rg_damage.h"

/* A non-owning view of one combatant's live state for the current turn. */
typedef struct {
    const char *side;
    rg_stats_t *stats;
    rg_status_t *status;
    const rg_skill_def_t *skill;
    bool is_player;
} rg_combatant_view_t;

static void rg_turn_result_begin(rg_turn_result_t *result, int turn_number) {
    memset(result, 0, sizeof(*result));
    result->turn_number = turn_number;
    result->outcome = RG_BATTLE_IN_PROGRESS;
}

static void rg_turn_add_event(rg_turn_result_t *result, const char *target, const char *type,
                              rg_fx_t amount, rg_fx_t absorbed, rg_fx_t hp_damage) {
    if (result->damage_event_count >= RG_BATTLE_MAX_DAMAGE_EVENTS) {
        return;
    }
    rg_damage_event_t *event = &result->damage_events[result->damage_event_count++];
    snprintf(event->target, sizeof(event->target), "%s", target);
    snprintf(event->type, sizeof(event->type), "%s", type);
    event->amount = amount;
    event->absorbed = absorbed;
    event->hp_damage = hp_damage;
}

static void rg_turn_add_skill_cast(rg_turn_result_t *result, int class_id) {
    if (result->skill_cast_count >= RG_BATTLE_MAX_SKILL_CASTS) {
        return;
    }
    result->skill_casts[result->skill_cast_count++] = class_id;
}

/* Applies a skill's effects to the user (self) or the target, scaling the
 * amount by the affinity multiplier when the player is attuned to the skill's
 * class. The original multiplies by 1.2; the exact rational 6/5 keeps integer
 * truncation in rg_status_apply_effect aligned with Godot's doubles. */
static void rg_battle_apply_skill_effects(const rg_skill_def_t *skill, rg_status_t *user_status,
                                          rg_status_t *target_status, bool has_affinity) {
    if (skill == NULL || skill->effect_count <= 0) {
        return;
    }
    for (int i = 0; i < skill->effect_count; i++) {
        const rg_skill_effect_t *effect = &skill->effects[i];
        rg_fx_t amount = rg_fx_from_double(effect->amount);
        if (has_affinity) {
            amount = rg_fx_mul_int_div(amount, 6, 5);
        }
        if (effect->target_self) {
            rg_status_apply_effect(user_status, effect->effect_type, amount);
        } else {
            rg_status_apply_effect(target_status, effect->effect_type, amount);
        }
    }
}

static void rg_combatant_tick_start(rg_combatant_view_t *combatant, rg_fx_t defense_divisor,
                                    rg_turn_result_t *result) {
    rg_status_event_t events[RG_STATUS_MAX_EVENTS];
    int count =
        rg_status_tick_turn_start(combatant->status, combatant->stats, defense_divisor, events);
    for (int i = 0; i < count; i++) {
        if (events[i].type == RG_STATUS_EVENT_BURN_TICK) {
            rg_turn_add_event(result, combatant->side, "burn", events[i].amount, 0,
                              events[i].amount);
        }
    }
}

static void rg_combatant_tick_end(rg_combatant_view_t *combatant, rg_turn_result_t *result) {
    rg_status_event_t events[RG_STATUS_MAX_EVENTS];
    int count = rg_status_tick_turn_end(combatant->status, combatant->stats, events);
    for (int i = 0; i < count; i++) {
        if (events[i].type == RG_STATUS_EVENT_POISON_TICK) {
            rg_turn_add_event(result, combatant->side, "poison", events[i].amount, 0,
                              events[i].amount);
        }
    }
}

typedef enum { RG_ACTION_CONTINUED = 0, RG_ACTION_ACTOR_DIED = 1 } rg_action_status_t;

/* Runs one combatant's action (bleed trigger, skill cast). Returns whether the
 * actor died to its own bleed before attacking. */
static rg_action_status_t rg_combatant_action(rg_battle_t *battle, rg_combatant_view_t *actor,
                                              rg_combatant_view_t *target, rg_fx_t defense_divisor,
                                              rg_turn_result_t *result, int *actions_taken) {
    const rg_skill_def_t *skill = actor->skill;
    if (skill == NULL || rg_fx_from_double(skill->mp_cost) > actor->stats->mp) {
        return RG_ACTION_CONTINUED;
    }

    rg_status_event_t bleed_event;
    if (rg_status_trigger_on_attack(actor->status, actor->stats, defense_divisor, &bleed_event)) {
        rg_turn_add_event(result, actor->side, "bleed", bleed_event.amount, 0, bleed_event.amount);
        if (rg_stats_is_defeated(actor->stats)) {
            return RG_ACTION_ACTOR_DIED;
        }
    }

    bool has_affinity =
        actor->is_player && rg_player_has_class_affinity(battle->player, skill->class_id);
    if (actor->is_player && skill->class_id >= 0) {
        rg_turn_add_skill_cast(result, skill->class_id);
    }

    rg_fx_t affinity_mult = has_affinity ? RG_DAMAGE_AFFINITY_MULT : RG_DAMAGE_NO_AFFINITY;
    rg_fx_t damage = rg_damage_calculate(skill, actor->stats, target->stats, defense_divisor,
                                         actor->status, target->status, affinity_mult);
    rg_status_absorb_t absorb = rg_status_absorb_damage(target->status, damage);
    target->stats->hp -= absorb.remaining_damage;
    actor->stats->mp -= rg_fx_from_double(skill->mp_cost);
    (*actions_taken)++;

    if (actor->is_player) {
        result->player_damage += damage;
    } else {
        result->enemy_damage += damage;
    }

    rg_turn_add_event(result, target->side, rg_skill_is_physical(skill) ? "physical" : "magic",
                      damage, absorb.absorbed, absorb.remaining_damage);
    rg_battle_apply_skill_effects(skill, actor->status, target->status, has_affinity);
    return RG_ACTION_CONTINUED;
}

void rg_battle_init(rg_battle_t *battle, rg_player_t *player, rg_enemy_t *enemy,
                    const rg_game_config_t *config) {
    memset(battle, 0, sizeof(*battle));
    battle->player = player;
    battle->enemy = enemy;
    if (config != NULL) {
        battle->config = *config;
    } else {
        rg_game_config_set_defaults(&battle->config);
    }
    battle->outcome = RG_BATTLE_IN_PROGRESS;
    battle->player_status = rg_status_make();
    battle->enemy_status = rg_status_make();
}

bool rg_battle_is_over(const rg_battle_t *battle) {
    return battle->outcome != RG_BATTLE_IN_PROGRESS;
}

int rg_battle_player_rotation_size(const rg_battle_t *battle) {
    return battle->player != NULL ? rg_player_unlocked_build_slots(battle->player) : 0;
}

int rg_battle_enemy_rotation_size(const rg_battle_t *battle) {
    return battle->enemy != NULL ? rg_enemy_unlocked_build_slots(battle->enemy) : 0;
}

int rg_battle_player_next_slot_index(const rg_battle_t *battle) {
    int total = rg_battle_player_rotation_size(battle);
    return total > 0 ? battle->player_active_slot_index % total : 0;
}

int rg_battle_enemy_next_slot_index(const rg_battle_t *battle) {
    int total = rg_battle_enemy_rotation_size(battle);
    return total > 0 ? battle->enemy_active_slot_index % total : 0;
}

const rg_skill_def_t *rg_battle_player_next_skill(const rg_battle_t *battle) {
    if (battle->player == NULL) {
        return NULL;
    }
    return rg_player_get_skill(battle->player, rg_battle_player_next_slot_index(battle));
}

const rg_skill_def_t *rg_battle_enemy_next_skill(const rg_battle_t *battle) {
    if (battle->enemy == NULL) {
        return NULL;
    }
    return rg_enemy_get_skill(battle->enemy, rg_battle_enemy_next_slot_index(battle));
}

void rg_battle_execute_turn(rg_battle_t *battle, rg_turn_result_t *result) {
    if (rg_battle_is_over(battle)) {
        rg_turn_result_begin(result, battle->turn_number);
        result->outcome = battle->outcome;
        return;
    }

    battle->turn_number += 1;
    rg_turn_result_begin(result, battle->turn_number);
    rg_fx_t defense_divisor = rg_fx_from_double(battle->config.battle_defense_divisor);

    int player_size = rg_battle_player_rotation_size(battle);
    battle->player_skill_index = rg_battle_player_next_slot_index(battle);
    const rg_skill_def_t *player_skill =
        rg_player_get_skill(battle->player, battle->player_skill_index);
    if (player_size > 0) {
        battle->player_active_slot_index = (battle->player_skill_index + 1) % player_size;
    }

    int enemy_size = rg_battle_enemy_rotation_size(battle);
    battle->enemy_skill_index = rg_battle_enemy_next_slot_index(battle);
    const rg_skill_def_t *enemy_skill =
        rg_enemy_get_skill(battle->enemy, battle->enemy_skill_index);
    if (enemy_size > 0) {
        battle->enemy_active_slot_index = (battle->enemy_skill_index + 1) % enemy_size;
    }

    bool player_first = battle->player->stats.speed >= battle->enemy->stats.speed;

    rg_combatant_view_t c1 = {
        player_first ? "player" : "enemy",
        player_first ? &battle->player->stats : &battle->enemy->stats,
        player_first ? &battle->player_status : &battle->enemy_status,
        player_first ? player_skill : enemy_skill,
        player_first,
    };
    rg_combatant_view_t c2 = {
        player_first ? "enemy" : "player",
        player_first ? &battle->enemy->stats : &battle->player->stats,
        player_first ? &battle->enemy_status : &battle->player_status,
        player_first ? enemy_skill : player_skill,
        !player_first,
    };

    /* --- Combatant 1 turn start --- */
    rg_combatant_tick_start(&c1, defense_divisor, result);
    if (rg_stats_is_defeated(c1.stats)) {
        battle->outcome = player_first ? RG_BATTLE_ENEMY_WON : RG_BATTLE_PLAYER_WON;
        result->outcome = battle->outcome;
        return;
    }

    /* --- Combatant 1 action --- */
    int actions_taken = 0;
    if (rg_combatant_action(battle, &c1, &c2, defense_divisor, result, &actions_taken) ==
        RG_ACTION_ACTOR_DIED) {
        battle->outcome = player_first ? RG_BATTLE_ENEMY_WON : RG_BATTLE_PLAYER_WON;
        result->outcome = battle->outcome;
        return;
    }
    if (rg_stats_is_defeated(c2.stats)) {
        battle->outcome = player_first ? RG_BATTLE_PLAYER_WON : RG_BATTLE_ENEMY_WON;
        result->actions_taken = actions_taken;
        result->outcome = battle->outcome;
        return;
    }

    /* --- Combatant 2 turn start --- */
    rg_combatant_tick_start(&c2, defense_divisor, result);
    if (rg_stats_is_defeated(c2.stats)) {
        battle->outcome = player_first ? RG_BATTLE_PLAYER_WON : RG_BATTLE_ENEMY_WON;
        result->outcome = battle->outcome;
        return;
    }

    /* --- Combatant 2 action --- */
    if (rg_combatant_action(battle, &c2, &c1, defense_divisor, result, &actions_taken) ==
        RG_ACTION_ACTOR_DIED) {
        battle->outcome = player_first ? RG_BATTLE_PLAYER_WON : RG_BATTLE_ENEMY_WON;
        result->outcome = battle->outcome;
        return;
    }
    if (rg_stats_is_defeated(c1.stats)) {
        battle->outcome = player_first ? RG_BATTLE_ENEMY_WON : RG_BATTLE_PLAYER_WON;
        result->actions_taken = actions_taken;
        result->outcome = battle->outcome;
        return;
    }

    /* --- Turn end phase (poison and duration decay) --- */
    rg_combatant_tick_end(&c1, result);
    rg_combatant_tick_end(&c2, result);

    if (rg_stats_is_defeated(c1.stats) || rg_stats_is_defeated(c2.stats)) {
        bool c1_defeated = rg_stats_is_defeated(c1.stats);
        bool c2_defeated = rg_stats_is_defeated(c2.stats);
        if (c1_defeated && !c2_defeated) {
            battle->outcome = player_first ? RG_BATTLE_ENEMY_WON : RG_BATTLE_PLAYER_WON;
        } else if (c2_defeated && !c1_defeated) {
            battle->outcome = player_first ? RG_BATTLE_PLAYER_WON : RG_BATTLE_ENEMY_WON;
        } else {
            /* Both died; the original prioritises player defeat. */
            battle->outcome = RG_BATTLE_ENEMY_WON;
        }
    }

    result->actions_taken = actions_taken;
    result->outcome = battle->outcome;
}

bool rg_battle_run_to_completion(rg_battle_t *battle, int max_turns, rg_turn_result_t *result) {
    bool ran = false;
    while (!rg_battle_is_over(battle) && battle->turn_number < max_turns) {
        rg_battle_execute_turn(battle, result);
        ran = true;
    }
    return ran;
}
