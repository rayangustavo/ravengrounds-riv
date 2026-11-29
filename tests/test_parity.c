#include <string.h>

#include "core/rg_database.h"
#include "core/rg_race.h"
#include "tests/rg_test.h"

static void test_parity_full_database_load(void) {
    rg_database_t db;
    rg_database_init(&db);

    bool ok = rg_database_load_from_files(&db, "assets/data/game_config.csv",
                                          "assets/data/classes.csv", "assets/data/skills.csv");

    if (!ok) {
        // Fallback relative to tests/ dir
        rg_database_init(&db);
        ok = rg_database_load_from_files(&db, "../assets/data/game_config.csv",
                                         "../assets/data/classes.csv", "../assets/data/skills.csv");
    }

    RG_CHECK(ok);
    RG_CHECK_EQ_INT(db.error_count, 0);

    // =========================================================================
    // 1. GAME CONFIG PARITY
    // =========================================================================
    RG_CHECK_EQ_INT((int)db.config.enemy_base_hp, 100);
    RG_CHECK_EQ_INT((int)db.config.enemy_base_mp, 100);
    RG_CHECK_EQ_INT((int)db.config.enemy_base_physical_power, 10);
    RG_CHECK_EQ_INT((int)db.config.enemy_base_magic_power, 10);
    RG_CHECK_EQ_INT((int)db.config.enemy_base_armor, 5);
    RG_CHECK_EQ_INT((int)db.config.enemy_base_magic_resistance, 5);
    RG_CHECK_EQ_INT((int)db.config.player_level_up_base_hp, 450);
    RG_CHECK_EQ_INT((int)db.config.player_level_up_scale_hp, 50);
    RG_CHECK_EQ_INT((int)db.config.player_level_up_base_mp, 450);
    RG_CHECK_EQ_INT((int)db.config.player_level_up_scale_mp, 50);
    RG_CHECK_EQ_INT((int)db.config.player_level_up_speed_add, 1);
    RG_CHECK_EQ_INT(db.config.shop_start_sp, 10);
    RG_CHECK_EQ_INT(db.config.shop_refresh_cost, 1);
    RG_CHECK_EQ_INT(db.config.shop_buy_cost, 3);
    RG_CHECK_EQ_INT(db.config.shop_sell_gain, 1);
    RG_CHECK_EQ_INT((int)db.config.battle_defense_divisor, 100);

    // =========================================================================
    // 2. CHARACTER CLASSES PARITY
    // =========================================================================
    RG_CHECK_EQ_INT(rg_database_class_count(&db), 8);

    const char *expected_class_names[8] = {"Warrior", "Witchcraft", "Mage",  "Rogue",
                                           "Archer",  "Guardian",   "Druid", "Priest"};
    const int expected_initial_skills[8] = {5, 7, 8, 3, 1, 2, 2, 2};
    const int expected_art_x[8] = {32, 0, 32, 96, 64, 128, 64, 32};
    const int expected_art_y[8] = {96, 128, 128, 0, 0, 32, 128, 64};

    for (int i = 0; i < 8; i++) {
        const rg_class_def_t *c = rg_database_get_class(&db, i);
        RG_CHECK(c != NULL);
        RG_CHECK_EQ_INT(c->id, i);
        RG_CHECK_STR_EQ(c->display_name, expected_class_names[i]);
        RG_CHECK_EQ_INT(c->initial_skill_id, expected_initial_skills[i]);
        RG_CHECK_EQ_INT(c->art_x, expected_art_x[i]);
        RG_CHECK_EQ_INT(c->art_y, expected_art_y[i]);

        // Initial skill must exist in the database
        RG_CHECK(rg_database_has_skill(&db, c->initial_skill_id));

        // Verify draft bonus stats match
        rg_stat_bonus_t bonus = rg_class_get_bonus_stats(i);
        if (i == 0) { // Warrior
            RG_CHECK_EQ_INT((int)bonus.hp, 40);
            RG_CHECK_EQ_INT((int)bonus.physical_power, 3);
            RG_CHECK_EQ_INT((int)bonus.armor, 2);
        } else if (i == 2) { // Mage
            RG_CHECK_EQ_INT((int)bonus.mp, 35);
            RG_CHECK_EQ_INT((int)bonus.magic_power, 4);
            RG_CHECK_EQ_INT((int)bonus.magic_resistance, 1);
            RG_CHECK_EQ_INT((int)bonus.critical_chance, 1);
        }
    }

    // Specific stats check on Warrior
    const rg_class_def_t *warrior = rg_database_get_class(&db, 0);
    RG_CHECK_EQ_INT((int)warrior->hp, 100);
    RG_CHECK_EQ_INT((int)warrior->mp, 100);
    RG_CHECK_EQ_INT((int)warrior->physical_power, 11);
    RG_CHECK_EQ_INT((int)warrior->magic_power, 10);
    RG_CHECK_EQ_INT((int)warrior->armor, 6);
    RG_CHECK_EQ_INT((int)warrior->magic_resistance, 6);
    RG_CHECK_EQ_INT((int)warrior->critical_chance, 2);
    RG_CHECK_EQ_INT((int)warrior->speed, 2);

    // =========================================================================
    // 3. SKILLS PARITY
    // =========================================================================
    RG_CHECK_EQ_INT(db.skill_count, 48);
    RG_CHECK_EQ_INT(rg_database_base_skill_count(&db), 24);

    const int *base_ids = rg_database_base_skill_ids(&db);
    for (int i = 0; i < 24; i++) {
        int expected_base_id = i + 1;
        RG_CHECK_EQ_INT(base_ids[i], expected_base_id);

        const rg_skill_def_t *base = rg_database_get_skill(&db, expected_base_id);
        RG_CHECK(base != NULL);
        RG_CHECK(rg_skill_is_base_skill(base));
        RG_CHECK_EQ_INT(base->level, 1);

        int up_id = rg_skill_upgraded_id(base);
        RG_CHECK_EQ_INT(up_id, expected_base_id + 24);
        RG_CHECK(rg_database_has_skill(&db, up_id));

        const rg_skill_def_t *up = rg_database_get_skill(&db, up_id);
        RG_CHECK(up != NULL);
        RG_CHECK(!rg_skill_is_base_skill(up));
        RG_CHECK_EQ_INT(up->level, 2);
    }

    // Check Skill 1: Wind Arrow
    const rg_skill_def_t *s1 = rg_database_get_skill(&db, 1);
    RG_CHECK_STR_EQ(s1->display_name, "Wind Arrow");
    RG_CHECK_EQ_INT((int)s1->physical, 100);
    RG_CHECK_EQ_INT((int)s1->magic, 0);
    RG_CHECK_EQ_INT((int)s1->mp_cost, 10);
    RG_CHECK(rg_skill_is_physical(s1));
    RG_CHECK_EQ_INT(s1->rank, 1);
    RG_CHECK_EQ_INT(s1->pool_copies, 4);
    RG_CHECK_EQ_INT(s1->class_id, 4);
    RG_CHECK_EQ_INT(s1->effect_count, 1);
    RG_CHECK(s1->effects[0].target_self == false);
    RG_CHECK_STR_EQ(s1->effects[0].effect_type, "vulnerable");
    RG_CHECK_EQ_INT((int)s1->effects[0].amount, 1);

    // Check Skill 2: Bash (compound effects: self:shield:25;target:weak:1)
    const rg_skill_def_t *s2 = rg_database_get_skill(&db, 2);
    RG_CHECK_STR_EQ(s2->display_name, "Bash");
    RG_CHECK_EQ_INT((int)s2->physical, 80);
    RG_CHECK_EQ_INT((int)s2->magic, 30);
    RG_CHECK_EQ_INT((int)s2->mp_cost, 10);
    RG_CHECK_EQ_INT(s2->class_id, 5);
    RG_CHECK_EQ_INT(s2->effect_count, 2);
    RG_CHECK(s2->effects[0].target_self == true);
    RG_CHECK_STR_EQ(s2->effects[0].effect_type, "shield");
    RG_CHECK_EQ_INT((int)s2->effects[0].amount, 25);
    RG_CHECK(s2->effects[1].target_self == false);
    RG_CHECK_STR_EQ(s2->effects[1].effect_type, "weak");
    RG_CHECK_EQ_INT((int)s2->effects[1].amount, 1);

    // Check Skill 26: Bash+ (compound effects: self:shield:50;target:weak:2)
    const rg_skill_def_t *s26 = rg_database_get_skill(&db, 26);
    RG_CHECK_STR_EQ(s26->display_name, "Bash+");
    RG_CHECK_EQ_INT((int)s26->physical, 160);
    RG_CHECK_EQ_INT((int)s26->magic, 60);
    RG_CHECK_EQ_INT(s26->effect_count, 2);
    RG_CHECK(s26->effects[0].target_self == true);
    RG_CHECK_STR_EQ(s26->effects[0].effect_type, "shield");
    RG_CHECK_EQ_INT((int)s26->effects[0].amount, 50);
    RG_CHECK(s26->effects[1].target_self == false);
    RG_CHECK_STR_EQ(s26->effects[1].effect_type, "weak");
    RG_CHECK_EQ_INT((int)s26->effects[1].amount, 2);

    // Check Skill 8: Fireball (Magic damage)
    const rg_skill_def_t *s8 = rg_database_get_skill(&db, 8);
    RG_CHECK_STR_EQ(s8->display_name, "Fireball");
    RG_CHECK(!rg_skill_is_physical(s8));
    RG_CHECK_EQ_INT((int)s8->magic, 110);
    RG_CHECK_EQ_INT(s8->effect_count, 1);
    RG_CHECK_STR_EQ(s8->effects[0].effect_type, "burn");
    RG_CHECK_EQ_INT((int)s8->effects[0].amount, 15);

    // =========================================================================
    // 4. RACES PARITY
    // =========================================================================
    RG_CHECK_EQ_INT(rg_race_count(), 5);
    RG_CHECK_STR_EQ(rg_race_get_by_id("halfling")->display_name, "Halfling");
    RG_CHECK_STR_EQ(rg_race_get_by_id("dwarf")->display_name, "Anão");
    RG_CHECK_STR_EQ(rg_race_get_by_id("human")->display_name, "Humano");
    RG_CHECK_STR_EQ(rg_race_get_by_id("elf")->display_name, "Elfo");
    RG_CHECK_STR_EQ(rg_race_get_by_id("orc")->display_name, "Orc");
    RG_CHECK_STR_EQ(rg_race_get_by_id("orc")->title, "O Colosso Acorrentado");
}

int main(void) {
    RG_RUN(test_parity_full_database_load);
    return rg_test_report();
}