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
    int slot_index;
    int rotation_size;
} rg_combatant_view_t;

static void rg_turn_result_begin(rg_turn_result_t *result, int turn_number) {
    memset(result, 0, sizeof(*result));
    result->turn_number = turn_number;
    result->outcome = RG_BATTLE_IN_PROGRESS;
}

static void rg_turn_add_event(rg_turn_result_t *result, const char *target, const char *type,
                              rg_fx_t amount, rg_fx_t absorbed, rg_fx_t hp_damage, bool is_crit) {
    if (result->damage_event_count >= RG_BATTLE_MAX_DAMAGE_EVENTS) {
        return;
    }
    rg_damage_event_t *event = &result->damage_events[result->damage_event_count++];
    snprintf(event->target, sizeof(event->target), "%s", target);
    snprintf(event->type, sizeof(event->type), "%s", type);
    event->amount = amount;
    event->absorbed = absorbed;
    event->hp_damage = hp_damage;
    event->is_crit = is_crit;
}

static void rg_turn_add_skill_cast(rg_turn_result_t *result, int class_id) {
    if (result->skill_cast_count >= RG_BATTLE_MAX_SKILL_CASTS) {
        return;
    }
    result->skill_casts[result->skill_cast_count++] = class_id;
}

static bool rg_battle_str_eq_ci(const char *a, const char *b) {
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a - 'A' + 'a') : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b - 'A' + 'a') : *b;
        if (ca != cb) {
            return false;
        }
    }
    return *a == '\0' && *b == '\0';
}

static rg_stats_t rg_battle_effective_stats(const rg_battle_t *battle,
                                            const rg_combatant_view_t *view,
                                            bool apply_player_pierce) {
    rg_stats_t eff = *view->stats;
    if (view->is_player) {
        eff.physical_power += battle->player_traits.add_physical_power;
        eff.magic_power += battle->player_traits.add_magic_power;
        eff.armor += battle->player_traits.add_armor;
        eff.magic_resistance += battle->player_traits.add_magic_resistance;
        eff.speed += battle->player_traits.add_speed;
        eff.critical_chance += battle->player_traits.add_crit_chance;
        eff.total_mp += battle->player_traits.add_max_mp;
        eff.mp += battle->player_extra_mp;
    } else if (apply_player_pierce && battle->player_traits.armor_pierce) {
        eff.armor = rg_fx_mul_int_div(eff.armor, 3, 4);
        eff.magic_resistance = rg_fx_mul_int_div(eff.magic_resistance, 3, 4);
    }
    return eff;
}

static void rg_battle_spend_player_mp(rg_battle_t *battle, rg_fx_t cost) {
    if (battle->player_extra_mp >= cost) {
        battle->player_extra_mp -= cost;
        return;
    }
    cost -= battle->player_extra_mp;
    battle->player_extra_mp = 0;
    battle->player->stats.mp -= cost;
}

static void rg_battle_regen_player_mp(rg_battle_t *battle, rg_fx_t regen) {
    rg_fx_t room = battle->player->stats.total_mp - battle->player->stats.mp;
    if (room >= regen) {
        battle->player->stats.mp += regen;
        return;
    }
    battle->player->stats.mp = battle->player->stats.total_mp;
    regen -= room;
    battle->player_extra_mp =
        rg_fx_clamp(battle->player_extra_mp + regen, 0, battle->player_traits.add_max_mp);
}

static bool rg_battle_condition_met(rg_effect_condition_t cond, int slot_index, int rotation_size,
                                    const rg_status_t *user_status,
                                    const rg_status_t *target_status) {
    switch (cond) {
    case RG_EFF_COND_NONE:
        return true;
    case RG_EFF_COND_SLOT0:
        return slot_index == 0;
    case RG_EFF_COND_SLOT_LAST:
        return rotation_size > 0 && slot_index == rotation_size - 1;
    case RG_EFF_COND_IF_BURN:
        return target_status->burn_stacks > 0;
    case RG_EFF_COND_IF_BLEED:
        return target_status->bleed_stacks > 0;
    case RG_EFF_COND_IF_POISON:
        return target_status->poison_stacks > 0;
    case RG_EFF_COND_IF_SHIELD:
        return user_status->shield_value > 0;
    case RG_EFF_COND_IF_WEAK:
        return target_status->weak_turns > 0;
    case RG_EFF_COND_IF_VULN:
        return target_status->vulnerable_turns > 0;
    }
    return false;
}

static rg_fx_t rg_battle_dwarf_dot_reduce(const rg_battle_t *battle, bool is_player,
                                          rg_fx_t raw_dmg, rg_fx_t *stats_hp) {
    if (!is_player || raw_dmg <= 0 || battle->player == NULL ||
        strcmp(battle->player->race_id, "dwarf") != 0) {
        return raw_dmg;
    }
    rg_fx_t reduced = rg_fx_mul_int_div(raw_dmg, 3, 4);
    if (reduced < RG_FX_ONE) {
        reduced = RG_FX_ONE;
    }
    *stats_hp += (raw_dmg - reduced);
    return reduced;
}

/* Applies a skill's effects to the user (self) or the target, scaling the
 * amount by the affinity multiplier when the player is attuned to the skill's
 * class. The original multiplies by 1.2; the exact rational 6/5 keeps integer
 * truncation in rg_status_apply_effect aligned with Godot's doubles. */
static void rg_battle_apply_skill_effects(const rg_battle_t *battle, const rg_skill_def_t *skill,
                                          rg_status_t *user_status, rg_status_t *target_status,
                                          bool has_affinity, bool actor_is_player, int slot_index,
                                          int rotation_size) {
    if (skill == NULL || skill->effect_count <= 0) {
        return;
    }
    for (int i = 0; i < skill->effect_count; i++) {
        const rg_skill_effect_t *effect = &skill->effects[i];
        if (!rg_battle_condition_met(effect->condition, slot_index, rotation_size, user_status,
                                     target_status)) {
            continue;
        }
        rg_fx_t amount = rg_fx_from_double(effect->amount);
        if (has_affinity) {
            amount = rg_fx_mul_int_div(amount, 6, 5);
        }
        if (actor_is_player && !effect->target_self) {
            if (battle->player_traits.extra_dot_stacks > 0 &&
                (rg_battle_str_eq_ci(effect->effect_type, "burn") ||
                 rg_battle_str_eq_ci(effect->effect_type, "poison") ||
                 rg_battle_str_eq_ci(effect->effect_type, "bleed"))) {
                amount += rg_fx_from_int(battle->player_traits.extra_dot_stacks);
            }
            if (battle->player_traits.extra_debuff_turns > 0 &&
                (rg_battle_str_eq_ci(effect->effect_type, "weak") ||
                 rg_battle_str_eq_ci(effect->effect_type, "vulnerable"))) {
                amount += rg_fx_from_int(battle->player_traits.extra_debuff_turns);
            }
        }
        if (effect->target_self) {
            rg_status_apply_effect(user_status, effect->effect_type, amount);
        } else {
            rg_status_apply_effect(target_status, effect->effect_type, amount);
        }
    }
}

static void rg_combatant_tick_start(rg_battle_t *battle, rg_combatant_view_t *combatant,
                                    rg_fx_t defense_divisor, rg_turn_result_t *result) {
    rg_fx_t start_shd =
        (combatant->is_player && battle->turn_number == 1) ? combatant->status->shield_value : 0;
    rg_stats_t eff_stats = rg_battle_effective_stats(battle, combatant, false);
    rg_status_event_t events[RG_STATUS_MAX_EVENTS];
    int count = rg_status_tick_turn_start(combatant->status, &eff_stats, defense_divisor, events);
    combatant->stats->hp = eff_stats.hp;
    if (start_shd > 0) {
        combatant->status->shield_value = start_shd;
    }
    for (int i = 0; i < count; i++) {
        if (events[i].type == RG_STATUS_EVENT_BURN_TICK) {
            rg_fx_t dmg = rg_battle_dwarf_dot_reduce(battle, combatant->is_player, events[i].amount,
                                                     &combatant->stats->hp);
            rg_turn_add_event(result, combatant->side, "burn", dmg, 0, dmg, false);
        }
    }
    if (combatant->is_player && !rg_stats_is_defeated(combatant->stats) &&
        battle->player_traits.turn_start_shield > 0) {
        combatant->status->shield_value += battle->player_traits.turn_start_shield;
    }
}

static void rg_combatant_tick_end(const rg_battle_t *battle, rg_combatant_view_t *combatant,
                                  rg_turn_result_t *result) {
    rg_status_event_t events[RG_STATUS_MAX_EVENTS];
    int count = rg_status_tick_turn_end(combatant->status, combatant->stats, events);
    for (int i = 0; i < count; i++) {
        if (events[i].type == RG_STATUS_EVENT_POISON_TICK) {
            rg_fx_t dmg = rg_battle_dwarf_dot_reduce(battle, combatant->is_player, events[i].amount,
                                                     &combatant->stats->hp);
            rg_turn_add_event(result, combatant->side, "poison", dmg, 0, dmg, false);
        }
    }
}

typedef enum { RG_ACTION_CONTINUED = 0, RG_ACTION_ACTOR_DIED = 1 } rg_action_status_t;

/* Runs one combatant's action (fatigue check, bleed trigger, skill cast).
 * Returns whether the actor died to fatigue or its own bleed. */
static rg_action_status_t rg_combatant_action(rg_battle_t *battle, rg_combatant_view_t *actor,
                                              rg_combatant_view_t *target, rg_fx_t defense_divisor,
                                              rg_turn_result_t *result, int *actions_taken) {
    const rg_skill_def_t *skill = actor->skill;
    if (skill == NULL) {
        return RG_ACTION_CONTINUED;
    }

    rg_fx_t mp_cost = rg_fx_from_double(skill->mp_cost);
    rg_fx_t avail_mp =
        actor->is_player ? (actor->stats->mp + battle->player_extra_mp) : actor->stats->mp;
    if (avail_mp <= 0 || mp_cost > avail_mp) {
        int *fatigue_turns =
            actor->is_player ? &battle->player_fatigue_turns : &battle->enemy_fatigue_turns;
        (*fatigue_turns)++;
        rg_fx_t fatigue_dmg = rg_fx_mul_int_div(actor->stats->total_hp, *fatigue_turns, 10);
        if (fatigue_dmg < RG_FX_ONE) {
            fatigue_dmg = RG_FX_ONE;
        }
        actor->stats->hp -= fatigue_dmg;
        rg_turn_add_event(result, actor->side, "fatigue", fatigue_dmg, 0, fatigue_dmg, false);
        if (rg_stats_is_defeated(actor->stats)) {
            return RG_ACTION_ACTOR_DIED;
        }
        return RG_ACTION_CONTINUED;
    }

    rg_stats_t eff_actor = rg_battle_effective_stats(battle, actor, false);
    rg_status_event_t bleed_event;
    if (rg_status_trigger_on_attack(actor->status, &eff_actor, defense_divisor, &bleed_event)) {
        actor->stats->hp = eff_actor.hp;
        rg_fx_t bleed_dmg = rg_battle_dwarf_dot_reduce(battle, actor->is_player, bleed_event.amount,
                                                       &actor->stats->hp);
        rg_turn_add_event(result, actor->side, "bleed", bleed_dmg, 0, bleed_dmg, false);
        if (rg_stats_is_defeated(actor->stats)) {
            return RG_ACTION_ACTOR_DIED;
        }
    }

    bool has_affinity =
        actor->is_player && rg_player_has_class_affinity(battle->player, skill->class_id);
    if (actor->is_player && skill->class_id >= 0) {
        rg_turn_add_skill_cast(result, skill->class_id);
    }

    rg_stats_t eff_target = rg_battle_effective_stats(battle, target, actor->is_player);
    rg_fx_t affinity_mult = has_affinity ? RG_DAMAGE_AFFINITY_MULT : RG_DAMAGE_NO_AFFINITY;
    rg_fx_t damage = rg_damage_calculate(skill, &eff_actor, &eff_target, defense_divisor,
                                         actor->status, target->status, affinity_mult);

    /* Orc Bloodlust passive: +20% skill damage when below 50% HP. */
    if (actor->is_player && battle->player != NULL && strcmp(battle->player->race_id, "orc") == 0 &&
        actor->stats->hp * 2 < actor->stats->total_hp) {
        damage = rg_fx_mul_int_div(damage, 6, 5);
    }

    /* Deterministic critical hit roll (capped at 75%). */
    rg_fx_t crit_pct = rg_fx_clamp(eff_actor.critical_chance, 0, rg_fx_from_int(75));
    int crit_bps = rg_fx_round(rg_fx_mul_int_div(crit_pct, 100, 1));
    if (crit_bps < 0) {
        crit_bps = 0;
    } else if (crit_bps > 7500) {
        crit_bps = 7500;
    }
    int roll = rg_rng_range(&battle->rng, 0, 9999);
    bool is_crit = (crit_bps > 0 && roll < crit_bps);
    if (is_crit) {
        if (actor->is_player && battle->player_traits.crit_damage_bonus) {
            damage = rg_fx_mul_int_div(damage, 7, 4);
        } else {
            damage = rg_fx_mul_int_div(damage, 3, 2);
        }
    }

    if (!actor->is_player && battle->player_traits.flat_damage_reduction > 0 && damage > 0) {
        damage -= battle->player_traits.flat_damage_reduction;
        if (damage < RG_FX_ONE) {
            damage = RG_FX_ONE;
        }
    }

    rg_status_absorb_t absorb = rg_status_absorb_damage(target->status, damage);
    target->stats->hp -= absorb.remaining_damage;
    if (actor->is_player) {
        rg_battle_spend_player_mp(battle, mp_cost);
        if (battle->player != NULL && strcmp(battle->player->race_id, "elf") == 0) {
            rg_battle_regen_player_mp(battle, rg_fx_from_int(3));
        }
    } else {
        actor->stats->mp -= mp_cost;
    }
    (*actions_taken)++;

    if (actor->is_player) {
        result->player_damage += damage;
    } else {
        result->enemy_damage += damage;
    }

    rg_turn_add_event(result, target->side, rg_skill_is_physical(skill) ? "physical" : "magic",
                      damage, absorb.absorbed, absorb.remaining_damage, is_crit);
    rg_battle_apply_skill_effects(battle, skill, actor->status, target->status, has_affinity,
                                  actor->is_player, actor->slot_index, actor->rotation_size);

    if (actor->is_player && battle->player_traits.cast_heal_hp > 0) {
        actor->stats->hp = rg_fx_clamp(actor->stats->hp + battle->player_traits.cast_heal_hp, 0,
                                       actor->stats->total_hp);
    }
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
    rg_rng_seed(&battle->rng, 1);
    battle->player_traits = rg_traits_compute_bonuses(player);
    battle->player_extra_mp = battle->player_traits.add_max_mp;
    if (battle->player_traits.start_shield > 0) {
        battle->player_status.shield_value += battle->player_traits.start_shield;
    }
    if (player != NULL && strcmp(player->race_id, "halfling") == 0) {
        battle->player_status.shield_value += rg_fx_from_int(15);
    }
}

void rg_battle_seed(rg_battle_t *battle, uint64_t seed) {
    if (battle == NULL) {
        return;
    }
    rg_rng_seed(&battle->rng, seed);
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

    rg_fx_t player_speed = battle->player->stats.speed + battle->player_traits.add_speed;
    bool player_first = player_speed >= battle->enemy->stats.speed;

    rg_combatant_view_t c1 = {
        player_first ? "player" : "enemy",
        player_first ? &battle->player->stats : &battle->enemy->stats,
        player_first ? &battle->player_status : &battle->enemy_status,
        player_first ? player_skill : enemy_skill,
        player_first,
        player_first ? battle->player_skill_index : battle->enemy_skill_index,
        player_first ? player_size : enemy_size,
    };
    rg_combatant_view_t c2 = {
        player_first ? "enemy" : "player",
        player_first ? &battle->enemy->stats : &battle->player->stats,
        player_first ? &battle->enemy_status : &battle->player_status,
        player_first ? enemy_skill : player_skill,
        !player_first,
        player_first ? battle->enemy_skill_index : battle->player_skill_index,
        player_first ? enemy_size : player_size,
    };

    /* --- Combatant 1 turn start --- */
    rg_combatant_tick_start(battle, &c1, defense_divisor, result);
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
    rg_combatant_tick_start(battle, &c2, defense_divisor, result);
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
    rg_combatant_tick_end(battle, &c1, result);
    rg_combatant_tick_end(battle, &c2, result);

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

    if (battle->outcome == RG_BATTLE_IN_PROGRESS && !rg_stats_is_defeated(&battle->player->stats)) {
        if (battle->player_traits.turn_end_regen_hp > 0) {
            battle->player->stats.hp =
                rg_fx_clamp(battle->player->stats.hp + battle->player_traits.turn_end_regen_hp, 0,
                            battle->player->stats.total_hp);
        }
        if (battle->player_traits.turn_end_regen_mp > 0) {
            rg_battle_regen_player_mp(battle, battle->player_traits.turn_end_regen_mp);
        }
    }

    if (battle->outcome == RG_BATTLE_IN_PROGRESS && battle->turn_number >= RG_BATTLE_MAX_TURNS) {
        if (battle->player->stats.hp >= battle->enemy->stats.hp) {
            battle->outcome = RG_BATTLE_PLAYER_WON;
        } else {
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
