#ifndef RG_TRAITS_H
#define RG_TRAITS_H

#include <stdbool.h>

#include "gameplay/rg_fixed.h"
#include "gameplay/rg_player.h"

#define RG_TRAIT_MAX_TIERS 3

typedef struct {
    const char *bonus;
    int count;
} rg_trait_tier_t;

typedef struct {
    int class_id;
    const char *label;
    rg_trait_tier_t tiers[RG_TRAIT_MAX_TIERS];
    int tier_count;
} rg_trait_def_t;

/* Cumulative combat bonuses computed from the player's build synergies. */
typedef struct {
    rg_fx_t add_physical_power;
    rg_fx_t add_magic_power;
    rg_fx_t add_armor;
    rg_fx_t add_magic_resistance;
    rg_fx_t add_speed;
    rg_fx_t add_crit_chance;
    rg_fx_t add_max_mp;
    rg_fx_t start_shield;
    rg_fx_t turn_start_shield;
    rg_fx_t cast_heal_hp;
    rg_fx_t turn_end_regen_hp;
    rg_fx_t turn_end_regen_mp;
    rg_fx_t flat_damage_reduction;
    int extra_dot_stacks;
    int extra_debuff_turns;
    bool crit_damage_bonus;
    bool armor_pierce;
} rg_trait_bonuses_t;

/* Returns the trait definition for the given class, or NULL if none. */
const rg_trait_def_t *rg_traits_get_for_class(int class_id);

/* Counts how many skills in the player's build belong to `class_id`. */
int rg_player_build_class_count(const rg_player_t *player, int class_id);

/* Computes cumulative combat bonuses for all active trait tiers on `player`. */
rg_trait_bonuses_t rg_traits_compute_bonuses(const rg_player_t *player);

#endif /* RG_TRAITS_H */
