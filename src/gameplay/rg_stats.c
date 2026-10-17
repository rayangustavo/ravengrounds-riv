#include "gameplay/rg_stats.h"

rg_stats_t rg_stats_make(void) {
    rg_stats_t stats;
    stats.hp = rg_fx_from_int(100);
    stats.total_hp = rg_fx_from_int(100);
    stats.mp = rg_fx_from_int(100);
    stats.total_mp = rg_fx_from_int(100);
    stats.physical_power = rg_fx_from_int(10);
    stats.total_physical_power = rg_fx_from_int(10);
    stats.magic_power = rg_fx_from_int(10);
    stats.total_magic_power = rg_fx_from_int(10);
    stats.armor = rg_fx_from_int(5);
    stats.total_armor = rg_fx_from_int(5);
    stats.magic_resistance = rg_fx_from_int(5);
    stats.total_magic_resistance = rg_fx_from_int(5);
    stats.speed = rg_fx_from_int(2);
    stats.total_speed = rg_fx_from_int(2);
    stats.critical_chance = 0;
    return stats;
}

rg_stats_t rg_stats_from_class(const rg_class_def_t *definition) {
    rg_stats_t stats = rg_stats_make();
    if (definition == NULL) {
        return stats;
    }
    stats.total_hp = rg_fx_from_double(definition->hp);
    stats.hp = stats.total_hp;
    stats.total_mp = rg_fx_from_double(definition->mp);
    stats.mp = stats.total_mp;
    stats.physical_power = rg_fx_from_double(definition->physical_power);
    stats.total_physical_power = stats.physical_power;
    stats.magic_power = rg_fx_from_double(definition->magic_power);
    stats.total_magic_power = stats.magic_power;
    stats.armor = rg_fx_from_double(definition->armor);
    stats.total_armor = stats.armor;
    stats.magic_resistance = rg_fx_from_double(definition->magic_resistance);
    stats.total_magic_resistance = stats.magic_resistance;
    stats.critical_chance = rg_fx_from_double(definition->critical_chance);
    stats.speed = rg_fx_from_double(definition->speed);
    stats.total_speed = stats.speed;
    return stats;
}

void rg_stats_restore_hp_and_mp(rg_stats_t *stats) {
    stats->hp = stats->total_hp;
    stats->mp = stats->total_mp;
}

bool rg_stats_is_defeated(const rg_stats_t *stats) { return stats->hp <= 0; }

void rg_stats_add_armor_bonuses(rg_stats_t *stats, const rg_armor_t *item) {
    if (item == NULL) {
        return;
    }
    stats->total_hp += item->total_hp;
    stats->hp += item->total_hp;
    stats->total_mp += item->total_mp;
    stats->mp += item->total_mp;
    stats->total_physical_power += item->total_physical_power;
    stats->physical_power += item->total_physical_power;
    stats->total_magic_power += item->total_magic_power;
    stats->magic_power += item->total_magic_power;
    stats->total_armor += item->total_armor;
    stats->armor += item->total_armor;
    stats->total_magic_resistance += item->total_magic_resistance;
    stats->magic_resistance += item->total_magic_resistance;
    stats->total_speed += item->total_speed;
    stats->speed += item->total_speed;
}

void rg_stats_remove_armor_bonuses(rg_stats_t *stats, const rg_armor_t *item) {
    if (item == NULL) {
        return;
    }
    stats->total_hp -= item->total_hp;
    stats->hp = rg_fx_clamp(stats->hp, rg_fx_from_int(1), stats->total_hp);
    stats->total_mp -= item->total_mp;
    stats->mp = rg_fx_clamp(stats->mp, 0, stats->total_mp);
    stats->total_physical_power -= item->total_physical_power;
    stats->physical_power -= item->total_physical_power;
    stats->total_magic_power -= item->total_magic_power;
    stats->magic_power -= item->total_magic_power;
    stats->total_armor -= item->total_armor;
    stats->armor -= item->total_armor;
    stats->total_magic_resistance -= item->total_magic_resistance;
    stats->magic_resistance -= item->total_magic_resistance;
    stats->total_speed -= item->total_speed;
    stats->speed -= item->total_speed;
}
