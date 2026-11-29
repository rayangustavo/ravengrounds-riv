#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gameplay/rg_battle.h"
#include "tests/rg_db.h"
#include "tests/rg_test.h"

/* Scenarios mirror gen_fixtures.gd BATTLE_SCENARIOS (same seeds, classes and
 * builds), which in turn mirror the original unit tests. */
typedef struct {
    int seed;
    int class_id;
    int enemy_level;
    int build[3];
} battle_scenario_t;

static const battle_scenario_t SCENARIOS[] = {
    {30, 0, 1, {5, -1, -1}}, {31, 0, 1, {5, 1, -1}},  {33, 2, 1, {8, 2, -1}},
    {42, 2, 1, {8, -1, -1}}, {30, 0, 5, {5, -1, -1}}, {33, 2, 4, {8, 2, -1}},
};
#define SCENARIO_COUNT ((int)(sizeof(SCENARIOS) / sizeof(SCENARIOS[0])))

static void setup_scenario(int index, rg_database_t *db, rg_player_t *player, rg_enemy_t *enemy,
                           rg_battle_t *battle) {
    const battle_scenario_t *scenario = &SCENARIOS[index];
    rg_rng_t rng;
    rg_rng_seed(&rng, (uint64_t)scenario->seed);

    rg_player_create(player, rg_database_get_class(db, scenario->class_id), db, &rng);
    for (int i = 0; i < 3; i++) {
        const rg_skill_def_t *skill =
            scenario->build[i] >= 0 ? rg_database_get_skill(db, scenario->build[i]) : NULL;
        rg_player_set_skill(player, i, skill);
    }

    rg_enemy_create(enemy, &rng, scenario->enemy_level, &db->config, db);
    rg_battle_init(battle, player, enemy, &db->config);
}

/* Mirrors tests/unit/test_battle_simulation.gd: a battle starts open and runs
 * to a decisive outcome. */
static void test_battle_runs_to_completion(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    rg_battle_t battle;
    setup_scenario(0, &db, &player, &enemy, &battle);
    RG_CHECK(!rg_battle_is_over(&battle));

    rg_turn_result_t result;
    rg_battle_execute_turn(&battle, &result);
    RG_CHECK_EQ_INT(result.turn_number, 1);
    RG_CHECK(result.actions_taken > 0);

    RG_CHECK(rg_battle_run_to_completion(&battle, 50, &result));
    RG_CHECK(rg_battle_is_over(&battle));
    RG_CHECK(result.outcome == RG_BATTLE_PLAYER_WON || result.outcome == RG_BATTLE_ENEMY_WON);
}

/* Rotation preview helpers mirror the original. */
static void test_battle_rotation_helpers(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    rg_battle_t battle;
    setup_scenario(0, &db, &player, &enemy, &battle);

    RG_CHECK_EQ_INT(rg_battle_player_rotation_size(&battle),
                    rg_player_unlocked_build_slots(&player));
    RG_CHECK_EQ_INT(rg_battle_enemy_rotation_size(&battle), rg_enemy_unlocked_build_slots(&enemy));
    RG_CHECK(rg_battle_player_next_skill(&battle) != NULL);
    RG_CHECK(rg_battle_enemy_next_skill(&battle) != NULL);
}

static void test_battle_crit_cap_multiplier_and_determinism(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    rg_battle_t battle;
    setup_scenario(0, &db, &player, &enemy, &battle);

    /* Cap at 75% even when critical_chance is 100%: over 200 rolls, both crits
     * and non-crits must occur. */
    player.stats.critical_chance = rg_fx_from_int(100);
    int crits = 0;
    int non_crits = 0;
    for (int i = 0; i < 200; i++) {
        rg_player_t p = player;
        rg_enemy_t e = enemy;
        p.stats.hp = rg_fx_from_int(500);
        p.stats.total_hp = rg_fx_from_int(500);
        p.stats.mp = rg_fx_from_int(500);
        e.stats.hp = rg_fx_from_int(500);
        e.stats.total_hp = rg_fx_from_int(500);
        e.stats.mp = rg_fx_from_int(500);
        rg_battle_t b;
        rg_battle_init(&b, &p, &e, &db.config);
        rg_battle_seed(&b, (uint64_t)(i + 1));
        rg_turn_result_t r;
        rg_battle_execute_turn(&b, &r);
        for (int j = 0; j < r.damage_event_count; j++) {
            if (strcmp(r.damage_events[j].target, "enemy") == 0 &&
                (strcmp(r.damage_events[j].type, "physical") == 0 ||
                 strcmp(r.damage_events[j].type, "magic") == 0)) {
                if (r.damage_events[j].is_crit) {
                    crits++;
                } else {
                    non_crits++;
                }
            }
        }
    }
    RG_CHECK(crits > 0);
    RG_CHECK(non_crits > 0);

    /* Determinism: same seed produces identical crit outcome and damage. */
    rg_player_t p1 = player, p2 = player;
    rg_enemy_t e1 = enemy, e2 = enemy;
    rg_battle_t b1, b2;
    rg_battle_init(&b1, &p1, &e1, &db.config);
    rg_battle_init(&b2, &p2, &e2, &db.config);
    rg_battle_seed(&b1, 4242);
    rg_battle_seed(&b2, 4242);
    rg_turn_result_t r1, r2;
    rg_battle_execute_turn(&b1, &r1);
    rg_battle_execute_turn(&b2, &r2);
    RG_CHECK_EQ_INT(r1.player_damage, r2.player_damage);
    RG_CHECK_EQ_INT(r1.damage_event_count, r2.damage_event_count);
}

static void test_battle_turn_limit_30_tie_and_hp(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    rg_battle_t battle;
    setup_scenario(0, &db, &player, &enemy, &battle);

    /* Clear skills so both sides skip turns without fatigue and reach turn 30. */
    for (int i = 0; i < RG_PLAYER_BUILD_SLOTS; i++) {
        player.build[i] = NULL;
    }
    for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
        enemy.build[i] = NULL;
    }

    /* Tie HP -> player wins. */
    player.stats.hp = rg_fx_from_int(100);
    enemy.stats.hp = rg_fx_from_int(100);
    rg_battle_init(&battle, &player, &enemy, &db.config);
    rg_turn_result_t res;
    RG_CHECK(rg_battle_run_to_completion(&battle, 50, &res));
    RG_CHECK_EQ_INT(battle.turn_number, RG_BATTLE_MAX_TURNS);
    RG_CHECK_EQ_INT(battle.outcome, RG_BATTLE_PLAYER_WON);

    /* Enemy higher HP -> enemy wins. */
    player.stats.hp = rg_fx_from_int(90);
    enemy.stats.hp = rg_fx_from_int(100);
    rg_battle_init(&battle, &player, &enemy, &db.config);
    RG_CHECK(rg_battle_run_to_completion(&battle, 50, &res));
    RG_CHECK_EQ_INT(battle.turn_number, RG_BATTLE_MAX_TURNS);
    RG_CHECK_EQ_INT(battle.outcome, RG_BATTLE_ENEMY_WON);
}

static void test_battle_mp_zero_fatigue_escalates(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    rg_battle_t battle;
    setup_scenario(0, &db, &player, &enemy, &battle);

    /* Remove enemy skills so enemy doesn't interfere; fill player slots and set MP to 0. */
    for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
        enemy.build[i] = NULL;
    }
    player.build[1] = player.build[0];
    player.build[2] = player.build[0];
    player.stats.total_hp = rg_fx_from_int(100);
    player.stats.hp = rg_fx_from_int(100);
    player.stats.mp = 0;

    rg_battle_init(&battle, &player, &enemy, &db.config);
    rg_turn_result_t res;

    /* Turn 1: 10% * 100 * 1 = 10 HP fatigue damage. */
    rg_battle_execute_turn(&battle, &res);
    RG_CHECK_EQ_INT(battle.player_fatigue_turns, 1);
    RG_CHECK_EQ_INT(rg_fx_round(player.stats.hp), 90);
    RG_CHECK_EQ_INT(res.actions_taken, 0);
    RG_CHECK(res.damage_event_count >= 1);
    RG_CHECK_STR_EQ(res.damage_events[0].type, "fatigue");
    RG_CHECK_EQ_INT(rg_fx_round(res.damage_events[0].hp_damage), 10);
    RG_CHECK(!res.damage_events[0].is_crit);

    /* Turn 2: 10% * 100 * 2 = 20 HP fatigue damage -> 70 HP left. */
    rg_battle_execute_turn(&battle, &res);
    RG_CHECK_EQ_INT(battle.player_fatigue_turns, 2);
    RG_CHECK_EQ_INT(rg_fx_round(player.stats.hp), 70);
}

static void test_battle_positional_and_conditional_effects(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    rg_battle_t battle;
    setup_scenario(0, &db, &player, &enemy, &battle);
    for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
        enemy.build[i] = NULL;
    }

    /* Skill with slot0:self:shield:10;slot_last:target:burn:2;if_shield:target:weak:1 */
    rg_skill_def_t cond_skill;
    memset(&cond_skill, 0, sizeof(cond_skill));
    cond_skill.id = 200;
    cond_skill.class_id = -1;
    cond_skill.physical = 10;
    cond_skill.mp_cost = 0;
    cond_skill.damage_type = RG_DAMAGE_PHYSICAL;
    cond_skill.effect_count = rg_skill_parse_effects(
        "slot0:self:shield:10;slot_last:target:burn:2;if_shield:target:weak:2", cond_skill.effects);
    RG_CHECK_EQ_INT(cond_skill.effect_count, 3);

    player.build[0] = &cond_skill;
    player.build[1] = NULL;
    player.build[2] = &cond_skill;
    rg_battle_init(&battle, &player, &enemy, &db.config);

    rg_turn_result_t res;
    /* Turn 1 (slot 0 of 3): slot0 fires -> +10 shield; if_shield fires -> +1 weak;
     * slot_last does NOT fire. */
    rg_battle_execute_turn(&battle, &res);
    RG_CHECK_EQ_INT(rg_fx_round(battle.player_status.shield_value), 10);
    RG_CHECK_EQ_INT(battle.enemy_status.weak_turns, 1);
    RG_CHECK_EQ_INT(battle.enemy_status.burn_stacks, 0);

    /* Turn 2 (slot 1 is NULL) -> Turn 3 (slot 2 of 3 = slot_last): +2 burn,
     * then enemy Turn 3 start ticks 1 burn off -> 1 stack remaining. */
    rg_battle_execute_turn(&battle, &res);
    rg_battle_execute_turn(&battle, &res);
    RG_CHECK_EQ_INT(battle.enemy_status.burn_stacks, 1);
}

static void test_battle_racial_passives(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    /* Halfling: -10 HP, +2 Spd, +5% Crit, +15 Shield on Turn 1. */
    rg_rng_t rng;
    rg_rng_seed(&rng, 5);
    rg_player_t halfling;
    rg_player_create_novice(&halfling, &db, &rng, "halfling");
    rg_player_unequip(&halfling, RG_ARMOR_SLOT_WEAPON1);
    RG_CHECK_EQ_INT(rg_fx_round(halfling.stats.total_hp), 90);
    RG_CHECK_EQ_INT(rg_fx_round(halfling.stats.speed), 4);
    RG_CHECK_EQ_INT(rg_fx_round(halfling.stats.critical_chance), 7);
    rg_enemy_t enemy;
    rg_enemy_create(&enemy, &rng, 1, &db.config, &db);
    rg_battle_t battle;
    rg_battle_init(&battle, &halfling, &enemy, &db.config);
    RG_CHECK_EQ_INT(rg_fx_round(battle.player_status.shield_value), 15);

    /* Elf: +20 MP, +2 Mag, +1 Spd, +3 MP restored on cast. */
    rg_player_t elf;
    rg_player_create_novice(&elf, &db, &rng, "elf");
    rg_player_unequip(&elf, RG_ARMOR_SLOT_WEAPON1);
    RG_CHECK_EQ_INT(rg_fx_round(elf.stats.total_mp), 120);
    RG_CHECK_EQ_INT(rg_fx_round(elf.stats.magic_power), 12);
    RG_CHECK_EQ_INT(rg_fx_round(elf.stats.speed), 3);
    const rg_skill_def_t *s1 = rg_database_get_skill(&db, 1); /* 10 MP cost */
    elf.build[0] = s1;
    for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
        enemy.build[i] = NULL;
    }
    rg_battle_init(&battle, &elf, &enemy, &db.config);
    rg_turn_result_t res;
    rg_battle_execute_turn(&battle, &res);
    /* 120 - 10 + 3 = 113 MP. */
    RG_CHECK_EQ_INT(rg_fx_round(elf.stats.mp), 113);

    /* Dwarf: +20 HP, +3 Arm, -1 Spd, -25% DoT damage. */
    rg_player_t dwarf;
    rg_player_create_novice(&dwarf, &db, &rng, "dwarf");
    rg_player_unequip(&dwarf, RG_ARMOR_SLOT_WEAPON1);
    RG_CHECK_EQ_INT(rg_fx_round(dwarf.stats.total_hp), 120);
    RG_CHECK_EQ_INT(rg_fx_round(dwarf.stats.armor), 8);
    RG_CHECK_EQ_INT(rg_fx_round(dwarf.stats.speed), 1);
    rg_battle_init(&battle, &dwarf, &enemy, &db.config);
    battle.player_status.poison_stacks = 8; /* 8 raw poison -> 6 with Dwarf -25%. */
    rg_battle_execute_turn(&battle, &res);
    RG_CHECK_EQ_INT(rg_fx_round(dwarf.stats.hp), 114);

    /* Orc: +10 HP, -10 MP, +3 Phys, +20% damage below 50% HP. */
    rg_player_t orc;
    rg_player_create_novice(&orc, &db, &rng, "orc");
    rg_player_unequip(&orc, RG_ARMOR_SLOT_WEAPON1);
    RG_CHECK_EQ_INT(rg_fx_round(orc.stats.total_hp), 110);
    RG_CHECK_EQ_INT(rg_fx_round(orc.stats.total_mp), 90);
    RG_CHECK_EQ_INT(rg_fx_round(orc.stats.physical_power), 13);
}

int main(void) {
    RG_RUN(test_battle_runs_to_completion);
    RG_RUN(test_battle_rotation_helpers);
    RG_RUN(test_battle_crit_cap_multiplier_and_determinism);
    RG_RUN(test_battle_turn_limit_30_tie_and_hp);
    RG_RUN(test_battle_mp_zero_fatigue_escalates);
    RG_RUN(test_battle_positional_and_conditional_effects);
    RG_RUN(test_battle_racial_passives);
    return rg_test_report();
}
