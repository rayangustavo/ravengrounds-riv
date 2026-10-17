#ifndef RG_ARMOR_H
#define RG_ARMOR_H

#include <stdbool.h>

#include "gameplay/rg_fixed.h"

/*
 * An equipment item (armour piece or weapon) and its stat bonuses.
 * Mirrors the original `Armor`. Pure data: the generator (rg_armor_gen) and
 * the player character own instances; `rg_stats` applies their bonuses.
 */

#define RG_ARMOR_NAME_MAX 32

/* Values index the player's equipment slots. */
typedef enum {
    RG_ARMOR_SLOT_HELMET = 0,
    RG_ARMOR_SLOT_CHEST = 1,
    RG_ARMOR_SLOT_LEGS = 2,
    RG_ARMOR_SLOT_BOOTS = 3,
    RG_ARMOR_SLOT_WEAPON1 = 4,
    RG_ARMOR_SLOT_WEAPON2 = 5
} rg_armor_slot_t;

#define RG_ARMOR_SLOT_COUNT 6

typedef struct {
    int level;
    char display_name[RG_ARMOR_NAME_MAX];
    rg_armor_slot_t slot;
    /* Variant index in the armour sprite sheet (unused by the current UI). */
    int art_index;
    rg_fx_t total_hp;
    rg_fx_t total_mp;
    rg_fx_t total_physical_power;
    rg_fx_t total_magic_power;
    rg_fx_t total_armor;
    rg_fx_t total_magic_resistance;
    rg_fx_t total_speed;
    rg_fx_t critical_chance;
} rg_armor_t;

/* Human-readable slot name, as the generator composes display names. */
const char *rg_armor_slot_name(rg_armor_slot_t slot);

/*
 * A nullable armour slot, used for equipment and bag arrays (the original
 * stores object references that may be null). `present` is false for an empty
 * slot; `item` is only meaningful when it is true.
 */
typedef struct {
    bool present;
    rg_armor_t item;
} rg_armor_opt_t;

/* An empty slot. */
rg_armor_opt_t rg_armor_opt_none(void);

/* A slot holding `item`. */
rg_armor_opt_t rg_armor_opt_some(const rg_armor_t *item);

#endif /* RG_ARMOR_H */
