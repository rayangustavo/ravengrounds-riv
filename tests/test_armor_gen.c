#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_armor_gen.h"
#include "tests/rg_fixture.h"
#include "tests/rg_test.h"

/* Replays the Godot-generated armour rolls: same seed, level and slot must
 * yield the same item, which also pins the generator's draw order. */
static void test_armor_rolls_match_godot(void) {
    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/armor_rolls.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_rng_t rng;
    bool active = false;
    int current_seed = -1;
    int current_level = -1;

    int rows = 0;
    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK(count >= 13);
        if (count < 13) {
            break;
        }

        int seed = atoi(cells[0]);
        int level = atoi(cells[1]);
        int slot = atoi(cells[2]);

        if (!active || seed != current_seed || level != current_level) {
            rg_rng_seed(&rng, (uint64_t)seed);
            active = true;
            current_seed = seed;
            current_level = level;
        }

        rg_armor_t item;
        rg_armor_gen_roll(&rng, level, (rg_armor_slot_t)slot, &item);

        RG_CHECK_EQ_INT(item.level, level);
        RG_CHECK_EQ_INT((int)item.slot, slot);
        RG_CHECK_EQ_INT(item.art_index, atoi(cells[3]));
        RG_CHECK_NEAR(rg_fx_to_double(item.total_hp), strtod(cells[4], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item.total_mp), strtod(cells[5], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item.total_physical_power), strtod(cells[6], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item.total_magic_power), strtod(cells[7], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item.total_armor), strtod(cells[8], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item.total_magic_resistance), strtod(cells[9], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item.total_speed), strtod(cells[10], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item.critical_chance), strtod(cells[11], NULL), 0.0001);
        RG_CHECK_STR_EQ(item.display_name, cells[12]);
        rows++;
    }

    RG_CHECK(rows > 0);
    rg_fixture_free(&fixture);
}

/* Replays the Godot-generated armour choice rolls: each group of `count`
 * choices is produced from one seed, drawing a slot then rolling per item. */
static void test_armor_choices_match_godot(void) {
    rg_fixture_t fixture;
    RG_CHECK(rg_fixture_load(&fixture, "fixtures/armor_choices.csv"));
    if (fixture.data == NULL) {
        return;
    }

    rg_rng_t rng;
    bool active = false;
    int current_seed = -1;
    int current_level = -1;
    int current_count = -1;
    rg_armor_t items[8];
    int produced = 0;

    int rows = 0;
    const char *cells[RG_FIXTURE_MAX_CELLS];
    int count;
    while ((count = rg_fixture_next_row(&fixture, cells)) > 0) {
        RG_CHECK(count >= 15);
        if (count < 15) {
            break;
        }

        int seed = atoi(cells[0]);
        int level = atoi(cells[1]);
        int group_count = atoi(cells[2]);
        int index = atoi(cells[3]);

        if (!active || seed != current_seed || level != current_level ||
            group_count != current_count) {
            rg_rng_seed(&rng, (uint64_t)seed);
            active = true;
            current_seed = seed;
            current_level = level;
            current_count = group_count;
            produced = rg_armor_gen_roll_choices(&rng, level, group_count, items, 8);
            RG_CHECK_EQ_INT(produced, group_count);
        }

        RG_CHECK(index >= 0 && index < produced);
        if (index < 0 || index >= produced) {
            break;
        }

        const rg_armor_t *item = &items[index];
        RG_CHECK_EQ_INT(item->level, level);
        RG_CHECK_EQ_INT((int)item->slot, atoi(cells[4]));
        RG_CHECK_EQ_INT(item->art_index, atoi(cells[5]));
        RG_CHECK_NEAR(rg_fx_to_double(item->total_hp), strtod(cells[6], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item->total_mp), strtod(cells[7], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item->total_physical_power), strtod(cells[8], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item->total_magic_power), strtod(cells[9], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item->total_armor), strtod(cells[10], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item->total_magic_resistance), strtod(cells[11], NULL),
                      0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item->total_speed), strtod(cells[12], NULL), 0.0001);
        RG_CHECK_NEAR(rg_fx_to_double(item->critical_chance), strtod(cells[13], NULL), 0.0001);
        RG_CHECK_STR_EQ(item->display_name, cells[14]);
        rows++;
    }

    RG_CHECK(rows > 0);
    rg_fixture_free(&fixture);
}

/* Names follow the adjective + slot-type composition. */
static void test_armor_names(void) {
    rg_rng_t rng;
    rg_rng_seed(&rng, 1);
    rg_armor_t helmet;
    rg_armor_gen_roll(&rng, 1, RG_ARMOR_SLOT_HELMET, &helmet);
    RG_CHECK(strstr(helmet.display_name, "Helmet") != NULL);

    rg_armor_t weapon;
    rg_armor_gen_roll(&rng, 1, RG_ARMOR_SLOT_WEAPON1, &weapon);
    RG_CHECK(strstr(weapon.display_name, "Weapon") != NULL);
}

int main(void) {
    RG_RUN(test_armor_rolls_match_godot);
    RG_RUN(test_armor_choices_match_godot);
    RG_RUN(test_armor_names);
    return rg_test_report();
}
