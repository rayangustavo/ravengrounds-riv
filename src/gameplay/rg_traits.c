#include "gameplay/rg_traits.h"

#include <stddef.h>
#include <string.h>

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
           .tiers = {{.count = 2, .bonus = "+3 Arm/Res"}, {.count = 3, .bonus = "+4 Phys Pwr"}},
           .tier_count = 2},
    [1] = {.class_id = 1,
           .label = "Witchcraft",
           .tiers = {{.count = 2, .bonus = "+1 DoT Stack"},
                     {.count = 3, .bonus = "+1 Debuff Turn"}},
           .tier_count = 2},
    [2] = {.class_id = 2,
           .label = "Mage",
           .tiers = {{.count = 2, .bonus = "+4 Mag Pwr"}, {.count = 3, .bonus = "+20 Max MP"}},
           .tier_count = 2},
    [3] = {.class_id = 3,
           .label = "Rogue",
           .tiers = {{.count = 2, .bonus = "+10% Crit"}, {.count = 3, .bonus = "+25% Crit Dmg"}},
           .tier_count = 2},
    [4] = {.class_id = 4,
           .label = "Archer",
           .tiers = {{.count = 2, .bonus = "+2 Speed"}, {.count = 3, .bonus = "25% Pierce"}},
           .tier_count = 2},
    [5] = {.class_id = 5,
           .label = "Guardian",
           .tiers = {{.count = 2, .bonus = "+5 Arm/+8 Shd"},
                     {.count = 3, .bonus = "+5 Res/-4 Dmg"}},
           .tier_count = 2},
    [6] = {.class_id = 6,
           .label = "Druid",
           .tiers = {{.count = 2, .bonus = "+2 Phys/Mag"}, {.count = 3, .bonus = "+4HP/+2MP Turn"}},
           .tier_count = 2},
    [7] = {.class_id = 7,
           .label = "Priest",
           .tiers = {{.count = 2, .bonus = "+6 Turn Shd"}, {.count = 3, .bonus = "+6 Heal/Cast"}},
           .tier_count = 2},
};

rg_trait_bonuses_t rg_traits_compute_bonuses(const rg_player_t *player) {
    rg_trait_bonuses_t bonuses;
    memset(&bonuses, 0, sizeof(bonuses));
    if (player == NULL) {
        return bonuses;
    }

    int c0 = rg_player_build_class_count(player, 0);
    if (c0 >= 2) {
        bonuses.add_armor += rg_fx_from_int(3);
        bonuses.add_magic_resistance += rg_fx_from_int(3);
    }
    if (c0 >= 3) {
        bonuses.add_physical_power += rg_fx_from_int(4);
    }

    int c1 = rg_player_build_class_count(player, 1);
    if (c1 >= 2) {
        bonuses.extra_dot_stacks += 1;
    }
    if (c1 >= 3) {
        bonuses.extra_debuff_turns += 1;
    }

    int c2 = rg_player_build_class_count(player, 2);
    if (c2 >= 2) {
        bonuses.add_magic_power += rg_fx_from_int(4);
    }
    if (c2 >= 3) {
        bonuses.add_max_mp += rg_fx_from_int(20);
    }

    int c3 = rg_player_build_class_count(player, 3);
    if (c3 >= 2) {
        bonuses.add_crit_chance += rg_fx_from_int(10);
    }
    if (c3 >= 3) {
        bonuses.crit_damage_bonus = true;
    }

    int c4 = rg_player_build_class_count(player, 4);
    if (c4 >= 2) {
        bonuses.add_speed += rg_fx_from_int(2);
    }
    if (c4 >= 3) {
        bonuses.armor_pierce = true;
    }

    int c5 = rg_player_build_class_count(player, 5);
    if (c5 >= 2) {
        bonuses.add_armor += rg_fx_from_int(5);
        bonuses.start_shield += rg_fx_from_int(8);
    }
    if (c5 >= 3) {
        bonuses.add_magic_resistance += rg_fx_from_int(5);
        bonuses.flat_damage_reduction += rg_fx_from_int(4);
    }

    int c6 = rg_player_build_class_count(player, 6);
    if (c6 >= 2) {
        bonuses.add_physical_power += rg_fx_from_int(2);
        bonuses.add_magic_power += rg_fx_from_int(2);
    }
    if (c6 >= 3) {
        bonuses.turn_end_regen_hp += rg_fx_from_int(4);
        bonuses.turn_end_regen_mp += rg_fx_from_int(2);
    }

    int c7 = rg_player_build_class_count(player, 7);
    if (c7 >= 2) {
        bonuses.turn_start_shield += rg_fx_from_int(6);
    }
    if (c7 >= 3) {
        bonuses.cast_heal_hp += rg_fx_from_int(6);
    }

    return bonuses;
}
