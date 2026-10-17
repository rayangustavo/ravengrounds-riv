#include <string.h>

#include "gameplay/rg_stats.h"
#include "tests/rg_test.h"

static rg_class_def_t make_class(double hp, double mp, double pp, double speed) {
    rg_class_def_t def;
    memset(&def, 0, sizeof(def));
    def.id = 0;
    def.hp = hp;
    def.mp = mp;
    def.physical_power = pp;
    def.magic_power = 10.0;
    def.armor = 5.0;
    def.magic_resistance = 5.0;
    def.critical_chance = 0.0;
    def.speed = speed;
    return def;
}

static void test_stats_defaults(void) {
    rg_stats_t stats = rg_stats_make();
    RG_CHECK_EQ_INT(rg_fx_round(stats.hp), 100);
    RG_CHECK_EQ_INT(rg_fx_round(stats.total_hp), 100);
    RG_CHECK_EQ_INT(rg_fx_round(stats.mp), 100);
    RG_CHECK_EQ_INT(rg_fx_round(stats.physical_power), 10);
    RG_CHECK_EQ_INT(rg_fx_round(stats.magic_power), 10);
    RG_CHECK_EQ_INT(rg_fx_round(stats.armor), 5);
    RG_CHECK_EQ_INT(rg_fx_round(stats.magic_resistance), 5);
    RG_CHECK_EQ_INT(rg_fx_round(stats.speed), 2);
    RG_CHECK_EQ_INT(rg_fx_round(stats.critical_chance), 0);
    RG_CHECK(!rg_stats_is_defeated(&stats));

    stats.hp = 0;
    RG_CHECK(rg_stats_is_defeated(&stats));
    stats.hp = rg_fx_from_int(-5);
    RG_CHECK(rg_stats_is_defeated(&stats));
}

static void test_stats_from_class(void) {
    rg_class_def_t def = make_class(250.0, 150.0, 20.0, 5.0);
    rg_stats_t stats = rg_stats_from_class(&def);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 250.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(stats.total_hp), 250.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(stats.mp), 150.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(stats.physical_power), 20.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(stats.speed), 5.0, 0.0001);
    RG_CHECK(!rg_stats_is_defeated(&stats));

    /* NULL is defensive: falls back to defaults. */
    rg_stats_t fallback = rg_stats_from_class(NULL);
    RG_CHECK_EQ_INT(rg_fx_round(fallback.hp), 100);
}

static void test_stats_armor_bonuses(void) {
    rg_stats_t stats = rg_stats_make();
    stats.hp = rg_fx_from_int(100);
    stats.total_hp = rg_fx_from_int(100);

    rg_armor_t item;
    memset(&item, 0, sizeof(item));
    item.total_hp = rg_fx_from_int(50);
    item.total_armor = rg_fx_from_int(10);

    rg_stats_add_armor_bonuses(&stats, &item);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 150.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(stats.total_hp), 150.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(stats.armor), 15.0, 0.0001);

    rg_stats_remove_armor_bonuses(&stats, &item);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 100.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(stats.total_hp), 100.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(stats.armor), 5.0, 0.0001);
}

static void test_stats_removal_clamping(void) {
    rg_stats_t stats = rg_stats_make();
    stats.total_hp = rg_fx_from_int(100);
    stats.hp = rg_fx_from_int(5); /* Low HP */

    rg_armor_t item;
    memset(&item, 0, sizeof(item));
    item.total_hp = rg_fx_from_int(50);

    /* Unequipping must never drop HP below 1. */
    rg_stats_remove_armor_bonuses(&stats, &item);
    RG_CHECK_NEAR(rg_fx_to_double(stats.total_hp), 50.0, 0.0001);
    RG_CHECK(rg_fx_to_double(stats.hp) >= 1.0);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 5.0, 0.0001);
}

static void test_stats_restore_hp_and_mp(void) {
    rg_stats_t stats = rg_stats_make();
    stats.hp = rg_fx_from_int(1);
    stats.mp = rg_fx_from_int(0);
    rg_stats_restore_hp_and_mp(&stats);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 100.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(stats.mp), 100.0, 0.0001);
}

static void test_armor_slot_names(void) {
    RG_CHECK_STR_EQ(rg_armor_slot_name(RG_ARMOR_SLOT_HELMET), "Helmet");
    RG_CHECK_STR_EQ(rg_armor_slot_name(RG_ARMOR_SLOT_CHEST), "Armor");
    RG_CHECK_STR_EQ(rg_armor_slot_name(RG_ARMOR_SLOT_LEGS), "Legs");
    RG_CHECK_STR_EQ(rg_armor_slot_name(RG_ARMOR_SLOT_BOOTS), "Boots");
    RG_CHECK_STR_EQ(rg_armor_slot_name(RG_ARMOR_SLOT_WEAPON1), "Weapon");
    RG_CHECK_STR_EQ(rg_armor_slot_name(RG_ARMOR_SLOT_WEAPON2), "Weapon");
}

int main(void) {
    RG_RUN(test_stats_defaults);
    RG_RUN(test_stats_from_class);
    RG_RUN(test_stats_armor_bonuses);
    RG_RUN(test_stats_removal_clamping);
    RG_RUN(test_stats_restore_hp_and_mp);
    RG_RUN(test_armor_slot_names);
    return rg_test_report();
}
