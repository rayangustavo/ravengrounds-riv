#ifndef RG_STATS_H
#define RG_STATS_H

#include <stdbool.h>

#include "core/rg_class.h"
#include "gameplay/rg_armor.h"
#include "gameplay/rg_fixed.h"

/*
 * Combat attributes of a combatant. Mirrors the original `Stats`.
 *
 * Each attribute has a current value and a `total_*` value. For HP/MP the
 * current value is spent in battle and `total_*` is the maximum; for the other
 * attributes the current value is the one the rules use and `total_*` includes
 * equipment. Level-up raises `speed` but not `total_speed`.
 */

typedef struct {
    rg_fx_t hp;
    rg_fx_t total_hp;
    rg_fx_t mp;
    rg_fx_t total_mp;
    rg_fx_t physical_power;
    rg_fx_t total_physical_power;
    rg_fx_t magic_power;
    rg_fx_t total_magic_power;
    rg_fx_t armor;
    rg_fx_t total_armor;
    rg_fx_t magic_resistance;
    rg_fx_t total_magic_resistance;
    rg_fx_t speed;
    rg_fx_t total_speed;
    rg_fx_t critical_chance;
} rg_stats_t;

/* Defaults of a freshly constructed `Stats`. */
rg_stats_t rg_stats_make(void);

/* Builds stats from a character class definition (all totals mirror current). */
rg_stats_t rg_stats_from_class(const rg_class_def_t *definition);

void rg_stats_restore_hp_and_mp(rg_stats_t *stats);

bool rg_stats_is_defeated(const rg_stats_t *stats);

/* Adds both current and total bonuses of `item`. */
void rg_stats_add_armor_bonuses(rg_stats_t *stats, const rg_armor_t *item);

/* Reverts add_armor_bonuses. HP is clamped to [1, total_hp] and MP to
 * [0, total_mp] instead of subtracted, so unequipping never kills. */
void rg_stats_remove_armor_bonuses(rg_stats_t *stats, const rg_armor_t *item);

#endif /* RG_STATS_H */
