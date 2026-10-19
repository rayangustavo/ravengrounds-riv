#include "gameplay/rg_traits.h"

#include <stddef.h>

#include "core/rg_class.h"

/* Forward declaration. */
static const rg_trait_def_t s_trait_defs[RG_MAX_CLASSES];

int rg_player_build_class_count(const rg_player_t *player, int class_id) {
    int i;
    int count = 0;

    if (player == NULL || class_id < 0) {
        return 0;
    }

    for (i = 0; i < RG_PLAYER_BUILD_SLOTS; i++) {
        if (player->build[i] != NULL && player->build[i]->class_id == class_id) {
            count++;
        }
    }

    return count;
}

const rg_trait_def_t *rg_traits_get_for_class(int class_id) {
    if (class_id < 0 || class_id >= RG_MAX_CLASSES) {
        return NULL;
    }
    if (s_trait_defs[class_id].class_id == class_id) {
        return &s_trait_defs[class_id];
    }
    return NULL;
}

static const rg_trait_def_t s_trait_defs[RG_MAX_CLASSES] = {
    [0] = {.class_id = 0,
           .label = "Warrior",
           .tiers = {{.count = 2, .bonus = "+Armor & Resist"},
                     {.count = 3, .bonus = "+Physical Power"}},
           .tier_count = 2},
    [1] = {.class_id = 1,
           .label = "Witchcraft",
           .tiers = {{.count = 2, .bonus = "+DoT/AoE"}, {.count = 3, .bonus = "+Effect Duration"}},
           .tier_count = 2},
    [2] = {.class_id = 2,
           .label = "Mage",
           .tiers = {{.count = 2, .bonus = "+Magic Power"}, {.count = 3, .bonus = "+Mana/AoE"}},
           .tier_count = 2},
    [3] = {.class_id = 3,
           .label = "Rogue",
           .tiers = {{.count = 2, .bonus = "+Crit/Dodge"}, {.count = 3, .bonus = "+Multihit"}},
           .tier_count = 2},
    [4] = {.class_id = 4,
           .label = "Archer",
           .tiers = {{.count = 2, .bonus = "+Atk Speed"}, {.count = 3, .bonus = "+Pierce"}},
           .tier_count = 2},
    [5] = {.class_id = 5,
           .label = "Guardian",
           .tiers = {{.count = 2, .bonus = "+Block/Armor"}, {.count = 3, .bonus = "+Taunt/Resist"}},
           .tier_count = 2},
    [6] = {.class_id = 6,
           .label = "Druid",
           .tiers = {{.count = 2, .bonus = "+Hybrid Power"}, {.count = 3, .bonus = "+Sustain"}},
           .tier_count = 2},
    [7] = {.class_id = 7,
           .label = "Priest",
           .tiers = {{.count = 2, .bonus = "+Heal/Shield"}, {.count = 3, .bonus = "+AoE Heal"}},
           .tier_count = 2},
};
