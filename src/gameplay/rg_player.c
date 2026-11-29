#include "gameplay/rg_player.h"

#include <stdio.h>
#include <string.h>

#include "core/rg_race.h"
#include "gameplay/rg_armor_gen.h"

void rg_player_init(rg_player_t *player) {
    memset(player, 0, sizeof(*player));
    player->level = 1;
    player->class_id = 0;
    player->initial_skill_id = 0;
    player->stats = rg_stats_make();
    for (int i = 0; i < RG_PLAYER_EQUIPMENT_SLOTS; i++) {
        player->equipment[i] = rg_armor_opt_none();
    }
    for (int i = 0; i < RG_PLAYER_BAG_SLOTS; i++) {
        player->bag[i] = rg_armor_opt_none();
    }
    for (int i = 0; i < RG_PLAYER_BUILD_SLOTS; i++) {
        player->build[i] = NULL;
    }
}

void rg_player_create_novice(rg_player_t *player, const rg_database_t *database, rg_rng_t *rng,
                             const char *race_id) {
    (void)database;
    rg_player_init(player);
    player->level = 1;
    player->class_id = -1;
    snprintf(player->character_class_name, sizeof(player->character_class_name), "%s", "Novice");
    snprintf(player->race_id, sizeof(player->race_id), "%s", race_id != NULL ? race_id : "human");

    const rg_race_def_t *race = rg_race_get_by_id(player->race_id);
    snprintf(player->race_name, sizeof(player->race_name), "%s",
             race != NULL ? race->display_name : "Humano");
    player->art_x = 0;
    player->art_y = 160;
    player->initial_skill_id = -1;

    /* Baseline Novice stats. */
    player->stats.total_hp = rg_fx_from_int(100);
    player->stats.hp = rg_fx_from_int(100);
    player->stats.total_mp = rg_fx_from_int(100);
    player->stats.mp = rg_fx_from_int(100);
    player->stats.physical_power = rg_fx_from_int(10);
    player->stats.magic_power = rg_fx_from_int(10);
    player->stats.armor = rg_fx_from_int(5);
    player->stats.magic_resistance = rg_fx_from_int(5);
    player->stats.critical_chance = rg_fx_from_int(2);
    player->stats.speed = rg_fx_from_int(2);

    /* Apply racial starting stat modifiers. */
    if (strcmp(player->race_id, "halfling") == 0) {
        player->stats.total_hp -= rg_fx_from_int(10);
        player->stats.speed += rg_fx_from_int(2);
        player->stats.critical_chance += rg_fx_from_int(5);
    } else if (strcmp(player->race_id, "dwarf") == 0) {
        player->stats.total_hp += rg_fx_from_int(20);
        player->stats.armor += rg_fx_from_int(3);
        player->stats.speed -= rg_fx_from_int(1);
    } else if (strcmp(player->race_id, "human") == 0) {
        player->stats.physical_power += rg_fx_from_int(1);
        player->stats.magic_power += rg_fx_from_int(1);
        player->stats.armor += rg_fx_from_int(1);
        player->stats.magic_resistance += rg_fx_from_int(1);
    } else if (strcmp(player->race_id, "elf") == 0) {
        player->stats.total_mp += rg_fx_from_int(20);
        player->stats.magic_power += rg_fx_from_int(2);
        player->stats.speed += rg_fx_from_int(1);
    } else if (strcmp(player->race_id, "orc") == 0) {
        player->stats.total_hp += rg_fx_from_int(10);
        player->stats.total_mp -= rg_fx_from_int(10);
        player->stats.physical_power += rg_fx_from_int(3);
    }
    player->stats.hp = player->stats.total_hp;
    player->stats.mp = player->stats.total_mp;

    rg_armor_t initial_weapon;
    rg_armor_gen_roll(rng, 1, RG_ARMOR_SLOT_WEAPON1, &initial_weapon);
    rg_player_equip(player, &initial_weapon);
}

void rg_player_create(rg_player_t *player, const rg_class_def_t *class_definition,
                      const rg_database_t *database, rg_rng_t *rng) {
    rg_player_init(player);
    if (class_definition == NULL) {
        return;
    }
    player->level = 1;
    player->class_id = class_definition->id;
    player->active_classes[player->active_class_count++] = class_definition->id;
    snprintf(player->character_class_name, sizeof(player->character_class_name), "%s",
             class_definition->display_name);
    player->art_x = class_definition->art_x;
    player->art_y = class_definition->art_y;
    player->initial_skill_id = class_definition->initial_skill_id;
    player->stats = rg_stats_from_class(class_definition);

    if (database != NULL && rg_database_has_skill(database, class_definition->initial_skill_id)) {
        player->build[0] = rg_database_get_skill(database, class_definition->initial_skill_id);
    }

    rg_armor_t initial_weapon;
    rg_armor_gen_roll(rng, 1, RG_ARMOR_SLOT_WEAPON1, &initial_weapon);
    rg_player_equip(player, &initial_weapon);
}

static bool rg_player_has_active_class(const rg_player_t *player, int class_id) {
    for (int i = 0; i < player->active_class_count; i++) {
        if (player->active_classes[i] == class_id) {
            return true;
        }
    }
    return false;
}

void rg_player_apply_class(rg_player_t *player, const rg_class_def_t *class_definition) {
    if (class_definition == NULL || rg_player_has_active_class(player, class_definition->id)) {
        return;
    }
    player->active_classes[player->active_class_count++] = class_definition->id;

    if (player->active_class_count == 1) {
        player->class_id = class_definition->id;
        snprintf(player->character_class_name, sizeof(player->character_class_name), "%s",
                 class_definition->display_name);
        player->art_x = class_definition->art_x;
        player->art_y = class_definition->art_y;
        player->initial_skill_id = class_definition->initial_skill_id;
    } else {
        char combined[RG_PLAYER_NAME_MAX + RG_CLASS_NAME_MAX + 8];
        snprintf(combined, sizeof(combined), "%s / %s", player->character_class_name,
                 class_definition->display_name);
        memcpy(player->character_class_name, combined, RG_PLAYER_NAME_MAX);
        player->character_class_name[RG_PLAYER_NAME_MAX - 1] = '\0';
    }

    rg_stat_bonus_t bonuses = rg_class_get_bonus_stats(class_definition->id);
    rg_fx_t hp = rg_fx_from_double(bonuses.hp);
    rg_fx_t mp = rg_fx_from_double(bonuses.mp);
    player->stats.total_hp += hp;
    player->stats.hp += hp;
    player->stats.total_mp += mp;
    player->stats.mp += mp;
    player->stats.physical_power += rg_fx_from_double(bonuses.physical_power);
    player->stats.magic_power += rg_fx_from_double(bonuses.magic_power);
    player->stats.armor += rg_fx_from_double(bonuses.armor);
    player->stats.magic_resistance += rg_fx_from_double(bonuses.magic_resistance);
    player->stats.critical_chance += rg_fx_from_double(bonuses.critical_chance);
    player->stats.speed += rg_fx_from_double(bonuses.speed);
}

bool rg_player_has_class_affinity(const rg_player_t *player, int class_id) {
    return class_id >= 0 && rg_player_has_active_class(player, class_id);
}

rg_armor_opt_t rg_player_equip(rg_player_t *player, const rg_armor_t *item) {
    if (item == NULL) {
        return rg_armor_opt_none();
    }
    rg_armor_t copy = *item;
    rg_armor_opt_t old = player->equipment[copy.slot];
    if (old.present) {
        rg_stats_remove_armor_bonuses(&player->stats, &old.item);
    }
    player->equipment[copy.slot] = rg_armor_opt_some(&copy);
    rg_stats_add_armor_bonuses(&player->stats, &copy);
    return old;
}

rg_armor_opt_t rg_player_unequip(rg_player_t *player, rg_armor_slot_t slot) {
    if (slot < 0 || slot >= RG_PLAYER_EQUIPMENT_SLOTS) {
        return rg_armor_opt_none();
    }
    rg_armor_opt_t old = player->equipment[slot];
    if (old.present) {
        rg_stats_remove_armor_bonuses(&player->stats, &old.item);
        player->equipment[slot] = rg_armor_opt_none();
    }
    return old;
}

int rg_player_add_to_bag(rg_player_t *player, const rg_armor_t *item) {
    if (item == NULL) {
        return -1;
    }
    for (int i = 0; i < RG_PLAYER_BAG_SLOTS; i++) {
        if (!player->bag[i].present) {
            player->bag[i] = rg_armor_opt_some(item);
            return i;
        }
    }
    return -1;
}

rg_armor_opt_t rg_player_remove_from_bag(rg_player_t *player, int slot_index) {
    if (slot_index < 0 || slot_index >= RG_PLAYER_BAG_SLOTS) {
        return rg_armor_opt_none();
    }
    rg_armor_opt_t item = player->bag[slot_index];
    player->bag[slot_index] = rg_armor_opt_none();
    return item;
}

const rg_armor_t *rg_player_get_bag_slot(const rg_player_t *player, int slot_index) {
    if (slot_index < 0 || slot_index >= RG_PLAYER_BAG_SLOTS) {
        return NULL;
    }
    return player->bag[slot_index].present ? &player->bag[slot_index].item : NULL;
}

void rg_player_set_bag_slot(rg_player_t *player, int slot_index, const rg_armor_t *item) {
    if (slot_index < 0 || slot_index >= RG_PLAYER_BAG_SLOTS) {
        return;
    }
    player->bag[slot_index] = item != NULL ? rg_armor_opt_some(item) : rg_armor_opt_none();
}

bool rg_player_equip_from_bag(rg_player_t *player, int bag_slot_index) {
    if (bag_slot_index < 0 || bag_slot_index >= RG_PLAYER_BAG_SLOTS) {
        return false;
    }
    if (!player->bag[bag_slot_index].present) {
        return false;
    }
    rg_armor_t item = player->bag[bag_slot_index].item;
    rg_armor_opt_t old_equipped = rg_player_equip(player, &item);
    player->bag[bag_slot_index] = old_equipped;
    return true;
}

bool rg_player_unequip_to_bag(rg_player_t *player, rg_armor_slot_t slot) {
    if (slot < 0 || slot >= RG_PLAYER_EQUIPMENT_SLOTS) {
        return false;
    }
    if (!player->equipment[slot].present) {
        return false;
    }
    int empty_idx = -1;
    for (int i = 0; i < RG_PLAYER_BAG_SLOTS; i++) {
        if (!player->bag[i].present) {
            empty_idx = i;
            break;
        }
    }
    if (empty_idx == -1) {
        return false;
    }
    rg_armor_opt_t unequipped_item = rg_player_unequip(player, slot);
    player->bag[empty_idx] = unequipped_item;
    return true;
}

static bool rg_armor_slots_are_weapons(rg_armor_slot_t a, rg_armor_slot_t b) {
    bool a_is_weapon = a == RG_ARMOR_SLOT_WEAPON1 || a == RG_ARMOR_SLOT_WEAPON2;
    bool b_is_weapon = b == RG_ARMOR_SLOT_WEAPON1 || b == RG_ARMOR_SLOT_WEAPON2;
    return a_is_weapon && b_is_weapon;
}

rg_armor_opt_t rg_player_equip_to_slot(rg_player_t *player, const rg_armor_t *item,
                                       rg_armor_slot_t target_slot) {
    if (item == NULL) {
        return rg_armor_opt_none();
    }
    rg_armor_t copy = *item;
    bool is_weapon_match = rg_armor_slots_are_weapons(copy.slot, target_slot);
    if (copy.slot != target_slot && !is_weapon_match) {
        return rg_armor_opt_none();
    }
    rg_armor_opt_t old = player->equipment[target_slot];
    if (old.present) {
        rg_stats_remove_armor_bonuses(&player->stats, &old.item);
    }
    player->equipment[target_slot] = rg_armor_opt_some(&copy);
    rg_stats_add_armor_bonuses(&player->stats, &copy);
    return old;
}

bool rg_player_swap_equip_slots(rg_player_t *player, rg_armor_slot_t slot_a,
                                rg_armor_slot_t slot_b) {
    if (slot_a == slot_b) {
        return false;
    }
    if (!rg_armor_slots_are_weapons(slot_a, slot_b)) {
        return false;
    }
    rg_armor_opt_t temp = player->equipment[slot_a];
    player->equipment[slot_a] = player->equipment[slot_b];
    player->equipment[slot_b] = temp;
    return true;
}

bool rg_player_swap_bag_slots(rg_player_t *player, int a, int b) {
    if (a < 0 || a >= RG_PLAYER_BAG_SLOTS || b < 0 || b >= RG_PLAYER_BAG_SLOTS || a == b) {
        return false;
    }
    rg_armor_opt_t temp = player->bag[a];
    player->bag[a] = player->bag[b];
    player->bag[b] = temp;
    return true;
}

bool rg_player_swap_equip_with_bag(rg_player_t *player, rg_armor_slot_t equip_slot,
                                   int bag_slot_index) {
    if (bag_slot_index < 0 || bag_slot_index >= RG_PLAYER_BAG_SLOTS) {
        return false;
    }
    rg_armor_opt_t bag_item = player->bag[bag_slot_index];
    rg_armor_opt_t equip_item = player->equipment[equip_slot];

    if (bag_item.present) {
        bool is_weapon_match = rg_armor_slots_are_weapons(bag_item.item.slot, equip_slot);
        if (bag_item.item.slot != equip_slot && !is_weapon_match) {
            return false;
        }
        rg_armor_t moving = bag_item.item;
        rg_armor_opt_t prev = rg_player_equip_to_slot(player, &moving, equip_slot);
        player->bag[bag_slot_index] = prev;
        return true;
    }
    if (equip_item.present) {
        rg_armor_opt_t unequipped = rg_player_unequip(player, equip_slot);
        player->bag[bag_slot_index] = unequipped;
        return true;
    }
    return false;
}

const rg_skill_def_t *rg_player_get_skill(const rg_player_t *player, int slot_index) {
    if (slot_index < 0 || slot_index >= RG_PLAYER_BUILD_SLOTS) {
        return NULL;
    }
    return player->build[slot_index];
}

void rg_player_set_skill(rg_player_t *player, int slot_index, const rg_skill_def_t *skill) {
    if (slot_index < 0 || slot_index >= RG_PLAYER_BUILD_SLOTS) {
        return;
    }
    player->build[slot_index] = skill;
}

int rg_player_unlocked_build_slots(const rg_player_t *player) {
    if (player->level <= 2) {
        return 3;
    }
    if (player->level <= 4) {
        return 4;
    }
    return RG_PLAYER_BUILD_SLOTS;
}

bool rg_player_is_slot_unlocked(const rg_player_t *player, int slot_index) {
    return slot_index >= 0 && slot_index < rg_player_unlocked_build_slots(player);
}

int rg_player_first_empty_build_slot(const rg_player_t *player) {
    int unlocked = rg_player_unlocked_build_slots(player);
    for (int i = 0; i < unlocked; i++) {
        if (player->build[i] == NULL) {
            return i;
        }
    }
    return -1;
}

bool rg_player_is_build_full(const rg_player_t *player) {
    return rg_player_first_empty_build_slot(player) == -1;
}

void rg_player_level_up(rg_player_t *player, const rg_game_config_t *config) {
    if (config == NULL) {
        return;
    }
    player->level += 1;
    rg_fx_t level = rg_fx_from_int(player->level);
    player->stats.total_hp = rg_fx_from_double(config->player_level_up_base_hp) +
                             rg_fx_mul(rg_fx_from_double(config->player_level_up_scale_hp), level);
    player->stats.total_mp = rg_fx_from_double(config->player_level_up_base_mp) +
                             rg_fx_mul(rg_fx_from_double(config->player_level_up_scale_mp), level);
    player->stats.speed += rg_fx_from_double(config->player_level_up_speed_add);
    for (int i = 0; i < RG_PLAYER_EQUIPMENT_SLOTS; i++) {
        const rg_armor_opt_t *slot = &player->equipment[i];
        if (slot->present && slot->item.level > 0) {
            player->stats.total_hp += slot->item.total_hp;
            player->stats.total_mp += slot->item.total_mp;
        }
    }
    player->stats.hp = player->stats.total_hp;
    player->stats.mp = player->stats.total_mp;
}
