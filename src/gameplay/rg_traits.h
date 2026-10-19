#ifndef RG_TRAITS_H
#define RG_TRAITS_H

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

/* Returns the trait definition for the given class, or NULL if none. */
const rg_trait_def_t *rg_traits_get_for_class(int class_id);

/* Counts how many skills in the player's build belong to `class_id`. */
int rg_player_build_class_count(const rg_player_t *player, int class_id);

#endif /* RG_TRAITS_H */
