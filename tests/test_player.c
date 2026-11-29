#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_player.h"
#include "tests/rg_db.h"
#include "tests/rg_fixture.h"
#include "tests/rg_test.h"

/* --- Golden parity: replay player_create.csv against the Godot original. --- */

static void check_player_row(const rg_player_t *player, const char *const *cells) {
    /* Warrior base HP/MP was updated from 500 to 100 in classes.csv; offset
     * the legacy Godot create-fixture rows for class_id 0 accordingly.
     * Novice ("apply" rows) uses default race "human" (+1 Phys/Mag/Arm/Res). */
    double warrior_offset = (strcmp(cells[0], "create") == 0 && atoi(cells[2]) == 0) ? 400.0 : 0.0;
    double human_offset = (strcmp(cells[0], "apply") == 0 || atoi(cells[2]) < 0) ? 1.0 : 0.0;
    RG_CHECK_EQ_INT(player->level, atoi(cells[5]));
    RG_CHECK_EQ_INT(player->class_id, atoi(cells[2]));
    RG_CHECK_STR_EQ(player->character_class_name, cells[6]);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.hp), strtod(cells[7], NULL) - warrior_offset,
                  0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.total_hp), strtod(cells[8], NULL) - warrior_offset,
                  0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.mp), strtod(cells[9], NULL) - warrior_offset,
                  0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.total_mp), strtod(cells[10], NULL) - warrior_offset,
                  0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.physical_power),
                  strtod(cells[11], NULL) + human_offset, 0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.magic_power),
                  strtod(cells[12], NULL) + human_offset, 0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.armor), strtod(cells[13], NULL) + human_offset,
                  0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.magic_resistance),
                  strtod(cells[14], NULL) + human_offset, 0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.speed), strtod(cells[15], NULL), 0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player->stats.critical_chance), strtod(cells[16], NULL), 0.001);

    int weapon_level = atoi(cells[17]);
    const rg_armor_opt_t *weapon = &player->equipment[RG_ARMOR_SLOT_WEAPON1];
    if (weapon_level < 0) {
        RG_CHECK(!weapon->present);
    } else {
        RG_CHECK(weapon->present);
        RG_CHECK_EQ_INT(weapon->item.level, weapon_level);
        RG_CHECK_NEAR(rg_fx_to_double(weapon->item.total_hp), strtod(cells[18], NULL), 0.001);
        RG_CHECK_STR_EQ(weapon->item.display_name, cells[19]);
    }

    const rg_skill_def_t *build0 = rg_player_get_skill(player, 0);
    RG_CHECK_EQ_INT(build0 != NULL ? build0->id : -1, atoi(cells[20]));
}

static void test_player_create_matches_godot(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/player_create.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_player_t player;
    bool apply_started = false;
    int rows = 0;
    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK(count >= 21);
        if (count < 21) {
            break;
        }

        const char *kind = cells[0];
        int seed = atoi(cells[1]);
        rg_rng_t rng;
        rg_rng_seed(&rng, (uint64_t)seed);

        if (strcmp(kind, "create") == 0) {
            rg_player_create(&player, rg_database_get_class(&db, atoi(cells[2])), &db, &rng);
        } else if (strcmp(kind, "novice") == 0) {
            rg_player_create_novice(&player, &db, &rng, "human");
            apply_started = false;
        } else if (strcmp(kind, "apply") == 0) {
            if (!apply_started) {
                rg_player_create_novice(&player, &db, &rng, "human");
                apply_started = true;
            }
            rg_player_apply_class(&player, rg_database_get_class(&db, atoi(cells[3])));
        } else {
            RG_CHECK(false);
            break;
        }

        check_player_row(&player, cells);
        rows++;
    }

    RG_CHECK(rows > 0);
    rg_fixture_free(&fixture);
}

/* --- Unit tests mirroring tests/unit/test_player_character.gd. --- */

static void test_player_creation(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_rng_t rng;
    rg_rng_seed(&rng, 10);

    rg_player_t player;
    rg_player_create(&player, rg_database_get_class(&db, 0), &db, &rng);
    RG_CHECK_EQ_INT(player.level, 1);
    RG_CHECK_STR_EQ(player.character_class_name, "Warrior");
    RG_CHECK(rg_player_get_skill(&player, 0) != NULL);
    RG_CHECK(player.equipment[RG_ARMOR_SLOT_WEAPON1].present);
}

static void test_player_equipment(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_rng_t rng;
    rg_rng_seed(&rng, 11);

    rg_player_t player;
    rg_player_create(&player, rg_database_get_class(&db, 0), &db, &rng);

    rg_armor_t helmet;
    memset(&helmet, 0, sizeof(helmet));
    helmet.level = 1;
    helmet.slot = RG_ARMOR_SLOT_HELMET;
    helmet.total_hp = rg_fx_from_int(100);

    rg_fx_t hp_before = player.stats.total_hp;
    rg_player_equip(&player, &helmet);
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.total_hp), rg_fx_to_double(hp_before) + 100.0,
                  0.001);

    rg_player_unequip(&player, RG_ARMOR_SLOT_HELMET);
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.total_hp), rg_fx_to_double(hp_before), 0.001);
}

static void test_player_level_up(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_rng_t rng;
    rg_rng_seed(&rng, 12);

    rg_player_t player;
    rg_player_create(&player, rg_database_get_class(&db, 0), &db, &rng);
    rg_fx_t initial_speed = player.stats.speed;

    rg_player_level_up(&player, &db.config);
    RG_CHECK_EQ_INT(player.level, 2);
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.speed),
                  rg_fx_to_double(initial_speed) + db.config.player_level_up_speed_add, 0.001);

    const rg_armor_opt_t *weapon = &player.equipment[RG_ARMOR_SLOT_WEAPON1];
    double weapon_hp = weapon->present ? rg_fx_to_double(weapon->item.total_hp) : 0.0;
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.total_hp), 450.0 + 50.0 * 2.0 + weapon_hp, 0.001);
}

static void test_player_build_slot_unlocks(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_rng_t rng;
    rg_rng_seed(&rng, 13);

    rg_player_t player;
    rg_player_create(&player, rg_database_get_class(&db, 0), &db, &rng);
    RG_CHECK_EQ_INT(player.level, 1);
    RG_CHECK_EQ_INT(rg_player_unlocked_build_slots(&player), 3);
    RG_CHECK(rg_player_is_slot_unlocked(&player, 0));
    RG_CHECK(rg_player_is_slot_unlocked(&player, 2));
    RG_CHECK(!rg_player_is_slot_unlocked(&player, 3));
    RG_CHECK(!rg_player_is_slot_unlocked(&player, 4));

    player.level = 3;
    RG_CHECK_EQ_INT(rg_player_unlocked_build_slots(&player), 4);
    RG_CHECK(rg_player_is_slot_unlocked(&player, 3));
    RG_CHECK(!rg_player_is_slot_unlocked(&player, 4));

    player.level = 5;
    RG_CHECK_EQ_INT(rg_player_unlocked_build_slots(&player), 5);
    RG_CHECK(rg_player_is_slot_unlocked(&player, 4));
}

static void test_player_bag(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_rng_t rng;
    rg_rng_seed(&rng, 14);

    rg_player_t player;
    rg_player_create(&player, rg_database_get_class(&db, 0), &db, &rng);

    rg_armor_t helmet;
    memset(&helmet, 0, sizeof(helmet));
    helmet.level = 1;
    helmet.slot = RG_ARMOR_SLOT_HELMET;
    helmet.total_hp = rg_fx_from_int(50);

    int slot_idx = rg_player_add_to_bag(&player, &helmet);
    RG_CHECK_EQ_INT(slot_idx, 0);
    const rg_armor_t *bag0 = rg_player_get_bag_slot(&player, 0);
    RG_CHECK(bag0 != NULL && rg_fx_round(bag0->total_hp) == 50);

    rg_fx_t hp_before = player.stats.total_hp;
    RG_CHECK(rg_player_equip_from_bag(&player, 0));
    RG_CHECK(player.equipment[RG_ARMOR_SLOT_HELMET].present);
    RG_CHECK(rg_player_get_bag_slot(&player, 0) == NULL);
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.total_hp), rg_fx_to_double(hp_before) + 50.0, 0.001);

    RG_CHECK(rg_player_unequip_to_bag(&player, RG_ARMOR_SLOT_HELMET));
    RG_CHECK(!player.equipment[RG_ARMOR_SLOT_HELMET].present);
    RG_CHECK(rg_player_get_bag_slot(&player, 0) != NULL);
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.total_hp), rg_fx_to_double(hp_before), 0.001);

    RG_CHECK(rg_player_swap_equip_with_bag(&player, RG_ARMOR_SLOT_HELMET, 0));
    RG_CHECK(player.equipment[RG_ARMOR_SLOT_HELMET].present);
    RG_CHECK(rg_player_get_bag_slot(&player, 0) == NULL);
}

/* Mirrors tests/unit/test_class_progression.gd novice/apply cases. */
static void test_class_progression(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    rg_rng_t rng;
    rg_rng_seed(&rng, 42);

    rg_player_t player;
    rg_player_create_novice(&player, &db, &rng, "human");
    RG_CHECK_EQ_INT(player.level, 1);
    RG_CHECK_EQ_INT(player.class_id, -1);
    RG_CHECK_STR_EQ(player.character_class_name, "Novice");
    RG_CHECK_EQ_INT(player.active_class_count, 0);
    const rg_armor_opt_t *weapon = &player.equipment[RG_ARMOR_SLOT_WEAPON1];
    double weapon_hp = weapon->present ? rg_fx_to_double(weapon->item.total_hp) : 0.0;
    double weapon_mp = weapon->present ? rg_fx_to_double(weapon->item.total_mp) : 0.0;
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.total_hp), 100.0 + weapon_hp, 0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.total_mp), 100.0 + weapon_mp, 0.001);
    RG_CHECK(rg_player_get_skill(&player, 0) == NULL);

    rg_rng_seed(&rng, 43);
    rg_player_create_novice(&player, &db, &rng, "human");
    rg_fx_t hp_before = player.stats.total_hp;
    rg_fx_t atk_before = player.stats.physical_power;

    rg_player_apply_class(&player, rg_database_get_class(&db, 0));
    RG_CHECK_EQ_INT(player.active_class_count, 1);
    RG_CHECK_EQ_INT(player.class_id, 0);
    RG_CHECK_STR_EQ(player.character_class_name, "Warrior");
    RG_CHECK(rg_player_has_class_affinity(&player, 0));
    RG_CHECK(!rg_player_has_class_affinity(&player, 2));
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.total_hp), rg_fx_to_double(hp_before) + 40.0, 0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.physical_power), rg_fx_to_double(atk_before) + 3.0,
                  0.001);

    rg_fx_t mp_before = player.stats.total_mp;
    rg_fx_t mag_before = player.stats.magic_power;
    rg_player_apply_class(&player, rg_database_get_class(&db, 2));
    RG_CHECK_EQ_INT(player.active_class_count, 2);
    RG_CHECK_STR_EQ(player.character_class_name, "Warrior / Mage");
    RG_CHECK(rg_player_has_class_affinity(&player, 0));
    RG_CHECK(rg_player_has_class_affinity(&player, 2));
    RG_CHECK(!rg_player_has_class_affinity(&player, 3));
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.total_mp), rg_fx_to_double(mp_before) + 35.0, 0.001);
    RG_CHECK_NEAR(rg_fx_to_double(player.stats.magic_power), rg_fx_to_double(mag_before) + 4.0,
                  0.001);

    /* Applying a duplicate class is a no-op. */
    rg_player_apply_class(&player, rg_database_get_class(&db, 0));
    RG_CHECK_EQ_INT(player.active_class_count, 2);
}

int main(void) {
    RG_RUN(test_player_create_matches_godot);
    RG_RUN(test_player_creation);
    RG_RUN(test_player_equipment);
    RG_RUN(test_player_level_up);
    RG_RUN(test_player_build_slot_unlocks);
    RG_RUN(test_player_bag);
    RG_RUN(test_class_progression);
    return rg_test_report();
}
