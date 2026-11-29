#include <stdio.h>
#include <string.h>

#include "gameplay/rg_battle.h"
#include "gameplay/rg_traits.h"
#include "tests/rg_db.h"
#include "tests/rg_test.h"

static rg_skill_def_t make_dummy_skill(int id, int class_id, double physical, double magic,
                                       double mp, rg_damage_type_t damage_type,
                                       const char *effect_type, double effect_amount,
                                       bool target_self) {
    rg_skill_def_t s;
    memset(&s, 0, sizeof(s));
    s.id = id;
    s.class_id = class_id;
    s.physical = physical;
    s.magic = magic;
    s.mp_cost = mp;
    s.damage_type = damage_type;
    if (effect_type != NULL) {
        s.effect_count = 1;
        s.effects[0].target_self = target_self;
        snprintf(s.effects[0].effect_type, sizeof(s.effects[0].effect_type), "%s", effect_type);
        s.effects[0].amount = effect_amount;
    }
    return s;
}

static void setup_base_combatants(const rg_database_t *db, rg_player_t *player, rg_enemy_t *enemy) {
    rg_rng_t rng;
    rg_rng_seed(&rng, 7);
    rg_player_create(player, rg_database_get_class(db, 0), db, &rng);
    for (int i = 0; i < RG_PLAYER_BUILD_SLOTS; i++) {
        player->build[i] = NULL;
    }
    player->level = 1;
    player->stats.total_hp = rg_fx_from_int(100);
    player->stats.hp = rg_fx_from_int(100);
    player->stats.total_mp = rg_fx_from_int(100);
    player->stats.mp = rg_fx_from_int(100);
    player->stats.speed = rg_fx_from_int(5);
    player->stats.critical_chance = 0;

    rg_enemy_create(enemy, &rng, 1, &db->config, db);
    for (int i = 0; i < RG_ENEMY_BUILD_SLOTS; i++) {
        enemy->build[i] = NULL;
    }
    enemy->stats.total_hp = rg_fx_from_int(100);
    enemy->stats.hp = rg_fx_from_int(100);
    enemy->stats.total_mp = rg_fx_from_int(100);
    enemy->stats.mp = rg_fx_from_int(100);
    enemy->stats.speed = rg_fx_from_int(5);
}

static void test_traits_compute_bonuses_all_classes(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    setup_base_combatants(&db, &player, &enemy);

    /* 1 skill -> no tier active. */
    rg_skill_def_t s = make_dummy_skill(100, 0, 10, 0, 0, RG_DAMAGE_PHYSICAL, NULL, 0, false);
    player.build[0] = &s;
    rg_trait_bonuses_t b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(b.add_armor, 0);
    RG_CHECK_EQ_INT(b.add_physical_power, 0);

    /* Class 0 (Warrior): 2 -> +3 Arm/Res; 3 -> +4 Phys Pwr. */
    player.build[1] = &s;
    b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_armor), 3);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_magic_resistance), 3);
    RG_CHECK_EQ_INT(b.add_physical_power, 0);

    player.build[2] = &s;
    b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_armor), 3);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_magic_resistance), 3);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_physical_power), 4);

    /* Class 1 (Witchcraft). */
    s.class_id = 1;
    b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(b.extra_dot_stacks, 1);
    RG_CHECK_EQ_INT(b.extra_debuff_turns, 1);

    /* Class 2 (Mage). */
    s.class_id = 2;
    b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_magic_power), 4);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_max_mp), 20);

    /* Class 3 (Rogue). */
    s.class_id = 3;
    b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_crit_chance), 10);
    RG_CHECK(b.crit_damage_bonus);

    /* Class 4 (Archer). */
    s.class_id = 4;
    b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_speed), 2);
    RG_CHECK(b.armor_pierce);

    /* Class 5 (Guardian). */
    s.class_id = 5;
    b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_armor), 5);
    RG_CHECK_EQ_INT(rg_fx_round(b.start_shield), 8);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_magic_resistance), 5);
    RG_CHECK_EQ_INT(rg_fx_round(b.flat_damage_reduction), 4);

    /* Class 6 (Druid). */
    s.class_id = 6;
    b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_physical_power), 2);
    RG_CHECK_EQ_INT(rg_fx_round(b.add_magic_power), 2);
    RG_CHECK_EQ_INT(rg_fx_round(b.turn_end_regen_hp), 4);
    RG_CHECK_EQ_INT(rg_fx_round(b.turn_end_regen_mp), 2);

    /* Class 7 (Priest). */
    s.class_id = 7;
    b = rg_traits_compute_bonuses(&player);
    RG_CHECK_EQ_INT(rg_fx_round(b.turn_start_shield), 6);
    RG_CHECK_EQ_INT(rg_fx_round(b.cast_heal_hp), 6);
}

static void test_traits_battle_wiring_isolation_and_effects(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));

    rg_player_t player;
    rg_enemy_t enemy;
    setup_base_combatants(&db, &player, &enemy);

    /* Mage x3: +4 Mag Pwr, +20 Max MP, and must NOT mutate player.stats.total_mp. */
    rg_skill_def_t mage_skill =
        make_dummy_skill(101, 2, 0, 10, 10, RG_DAMAGE_MAGIC, NULL, 0, false);
    player.build[0] = &mage_skill;
    player.build[1] = &mage_skill;
    player.build[2] = &mage_skill;

    rg_fx_t orig_total_mp = player.stats.total_mp;
    rg_fx_t orig_mag_pwr = player.stats.magic_power;

    rg_battle_t battle;
    rg_battle_init(&battle, &player, &enemy, &db.config);
    RG_CHECK_EQ_INT(rg_fx_round(battle.player_extra_mp), 20);

    rg_turn_result_t res;
    rg_battle_execute_turn(&battle, &res);
    RG_CHECK_EQ_INT(player.stats.total_mp, orig_total_mp);
    RG_CHECK_EQ_INT(player.stats.magic_power, orig_mag_pwr);
    /* 10 MP spent from the +20 bonus pool -> 10 extra MP left, base MP untouched. */
    RG_CHECK_EQ_INT(rg_fx_round(battle.player_extra_mp), 10);
    RG_CHECK_EQ_INT(player.stats.mp, orig_total_mp);

    /* Witchcraft x3: +1 DoT stack & +1 debuff turn. */
    setup_base_combatants(&db, &player, &enemy);
    rg_skill_def_t witch_dot =
        make_dummy_skill(102, 1, 0, 5, 0, RG_DAMAGE_MAGIC, "poison", 1, false);
    rg_skill_def_t witch_deb = make_dummy_skill(103, 1, 0, 5, 0, RG_DAMAGE_MAGIC, "weak", 1, false);
    rg_skill_def_t witch_pad = make_dummy_skill(104, 1, 0, 5, 0, RG_DAMAGE_MAGIC, NULL, 0, false);
    player.build[0] = &witch_dot;
    player.build[1] = &witch_deb;
    player.build[2] = &witch_pad;
    rg_battle_init(&battle, &player, &enemy, &db.config);
    rg_battle_execute_turn(&battle, &res);
    /* Turn 1 applies 1 + 1 = 2 poison stacks; turn-end ticks 1 off -> 1 left. */
    RG_CHECK_EQ_INT(battle.enemy_status.poison_stacks, 1);

    /* Guardian x3: +8 start shield & -4 flat damage reduction (min 1). */
    setup_base_combatants(&db, &player, &enemy);
    rg_skill_def_t guard_skill =
        make_dummy_skill(105, 5, 5, 0, 0, RG_DAMAGE_PHYSICAL, NULL, 0, false);
    rg_skill_def_t enemy_hit =
        make_dummy_skill(106, 0, 10, 0, 0, RG_DAMAGE_PHYSICAL, NULL, 0, false);
    player.build[0] = &guard_skill;
    player.build[1] = &guard_skill;
    player.build[2] = &guard_skill;
    enemy.build[0] = &enemy_hit;
    rg_battle_init(&battle, &player, &enemy, &db.config);
    RG_CHECK_EQ_INT(rg_fx_round(battle.player_status.shield_value), 8);
    rg_battle_execute_turn(&battle, &res);
    RG_CHECK(player.stats.hp >= rg_fx_from_int(95));

    /* Druid x3: +4 HP & +2 MP turn-end regen clamped to max. */
    setup_base_combatants(&db, &player, &enemy);
    rg_skill_def_t druid_skill =
        make_dummy_skill(107, 6, 5, 5, 10, RG_DAMAGE_MAGIC, NULL, 0, false);
    player.build[0] = &druid_skill;
    player.build[1] = &druid_skill;
    player.build[2] = &druid_skill;
    player.stats.hp = rg_fx_from_int(90);
    rg_battle_init(&battle, &player, &enemy, &db.config);
    rg_battle_execute_turn(&battle, &res);
    RG_CHECK_EQ_INT(rg_fx_round(player.stats.hp), 94);
    RG_CHECK_EQ_INT(rg_fx_round(player.stats.mp), 92);

    /* Priest x3: +6 turn-start shield & +6 cast heal. */
    setup_base_combatants(&db, &player, &enemy);
    rg_skill_def_t priest_skill =
        make_dummy_skill(108, 7, 0, 5, 0, RG_DAMAGE_MAGIC, NULL, 0, false);
    player.build[0] = &priest_skill;
    player.build[1] = &priest_skill;
    player.build[2] = &priest_skill;
    player.stats.hp = rg_fx_from_int(80);
    rg_battle_init(&battle, &player, &enemy, &db.config);
    rg_battle_execute_turn(&battle, &res);
    RG_CHECK_EQ_INT(rg_fx_round(battle.player_status.shield_value), 6);
    RG_CHECK_EQ_INT(rg_fx_round(player.stats.hp), 86);
}

int main(void) {
    RG_RUN(test_traits_compute_bonuses_all_classes);
    RG_RUN(test_traits_battle_wiring_isolation_and_effects);
    return rg_test_report();
}
