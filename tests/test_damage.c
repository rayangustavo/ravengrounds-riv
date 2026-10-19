#include <string.h>

#include "gameplay/rg_damage.h"
#include "tests/rg_test.h"

static rg_skill_def_t make_skill(double physical, double magic, rg_damage_type_t type) {
    rg_skill_def_t skill;
    memset(&skill, 0, sizeof(skill));
    skill.id = 1;
    skill.physical = physical;
    skill.magic = magic;
    skill.damage_type = type;
    return skill;
}

/* Mirrors the original test_damage.gd cases. */
static void test_damage_formulas(void) {
    rg_skill_def_t skill = make_skill(100.0, 0.0, RG_DAMAGE_PHYSICAL);

    rg_stats_t attacker = rg_stats_make();
    attacker.physical_power = rg_fx_from_double(50.0);

    rg_stats_t defender = rg_stats_make();
    defender.armor = rg_fx_from_double(100.0);

    rg_fx_t raw = rg_damage_calculate_raw(&skill, &attacker);
    RG_CHECK_NEAR(rg_fx_to_double(raw), 50.0, 0.0001);

    /* 50 * (1 - 100 / (100 + 100)) = 25. */
    rg_fx_t mitigated =
        rg_damage_calculate(&skill, &attacker, &defender, rg_fx_from_int(100), NULL, NULL,
                           RG_DAMAGE_NO_AFFINITY);
    RG_CHECK_NEAR(rg_fx_to_double(mitigated), 25.0, 0.0001);

    /* Magic: 200% * 30 = 60, 25 / (25 + 100) mitigation -> 48. */
    rg_skill_def_t magic_skill = make_skill(0.0, 200.0, RG_DAMAGE_MAGIC);
    attacker.magic_power = rg_fx_from_double(30.0);
    defender.magic_resistance = rg_fx_from_double(25.0);
    rg_fx_t magic_dmg =
        rg_damage_calculate(&magic_skill, &attacker, &defender, rg_fx_from_int(100), NULL, NULL,
                            RG_DAMAGE_NO_AFFINITY);
    RG_CHECK_NEAR(rg_fx_to_double(magic_dmg), 48.0, 0.0001);
}

/* The two terms of the raw damage, exposed for the shop's scaling formula. */
static void test_damage_raw_parts(void) {
    rg_skill_def_t skill = make_skill(80.0, 30.0, RG_DAMAGE_PHYSICAL);

    rg_stats_t attacker = rg_stats_make();
    attacker.physical_power = rg_fx_from_int(10);
    attacker.magic_power = rg_fx_from_int(8);

    rg_fx_t physical = 0;
    rg_fx_t magic = 0;

    rg_damage_calculate_raw_parts(&skill, &attacker, &physical, &magic);
    RG_CHECK_NEAR(rg_fx_to_double(physical), 8.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(magic), 2.4, 0.0001);

    /* The parts sum to exactly what the battle resolves as raw damage. */
    RG_CHECK_NEAR(rg_fx_to_double(physical + magic),
                  rg_fx_to_double(rg_damage_calculate_raw(&skill, &attacker)), 0.0001);

    /* Missing arguments yield zero terms instead of reading through NULL. */
    physical = 1;
    magic = 1;
    rg_damage_calculate_raw_parts(NULL, &attacker, &physical, &magic);
    RG_CHECK_NEAR(rg_fx_to_double(physical), 0.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(magic), 0.0, 0.0001);

    /* Either out pointer may be NULL. */
    magic = 0;
    rg_damage_calculate_raw_parts(&skill, &attacker, NULL, &magic);
    RG_CHECK_NEAR(rg_fx_to_double(magic), 2.4, 0.0001);
}

/* Mirrors the Weak/Vulnerable multiplier cases from test_status_effects.gd. */
static void test_damage_status_multipliers(void) {
    rg_skill_def_t phys_skill = make_skill(100.0, 0.0, RG_DAMAGE_PHYSICAL);
    rg_skill_def_t magic_skill = make_skill(0.0, 100.0, RG_DAMAGE_MAGIC);

    rg_stats_t attacker = rg_stats_make();
    attacker.physical_power = rg_fx_from_double(100.0);
    attacker.magic_power = rg_fx_from_double(100.0);

    rg_stats_t defender = rg_stats_make();
    defender.armor = 0;
    defender.magic_resistance = 0;

    rg_status_t atk_status = rg_status_make();
    rg_status_t def_status = rg_status_make();
    rg_fx_t divisor = rg_fx_from_int(100);

    RG_CHECK_NEAR(rg_fx_to_double(rg_damage_calculate(&phys_skill, &attacker, &defender, divisor,
                                                      NULL, NULL, RG_DAMAGE_NO_AFFINITY)),
                  100.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(rg_damage_calculate(&magic_skill, &attacker, &defender, divisor,
                                                      NULL, NULL, RG_DAMAGE_NO_AFFINITY)),
                  100.0, 0.0001);

    /* Attacker weak: -25%. */
    rg_status_apply_effect(&atk_status, "weak", rg_fx_from_double(2.0));
    RG_CHECK(rg_status_is_weak(&atk_status));
    RG_CHECK_NEAR(rg_fx_to_double(rg_damage_calculate(&phys_skill, &attacker, &defender, divisor,
                                                      &atk_status, NULL, RG_DAMAGE_NO_AFFINITY)),
                  75.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(rg_damage_calculate(&magic_skill, &attacker, &defender, divisor,
                                                      &atk_status, NULL, RG_DAMAGE_NO_AFFINITY)),
                  75.0, 0.0001);

    /* Defender vulnerable: +25%. */
    rg_status_apply_effect(&def_status, "vulnerable", rg_fx_from_double(2.0));
    RG_CHECK(rg_status_is_vulnerable(&def_status));
    RG_CHECK_NEAR(rg_fx_to_double(rg_damage_calculate(&phys_skill, &attacker, &defender, divisor,
                                                      NULL, &def_status, RG_DAMAGE_NO_AFFINITY)),
                  125.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(rg_damage_calculate(&magic_skill, &attacker, &defender, divisor,
                                                      NULL, &def_status, RG_DAMAGE_NO_AFFINITY)),
                  125.0, 0.0001);

    /* Both: 100 * 0.75 * 1.25 = 93.75. */
    RG_CHECK_NEAR(rg_fx_to_double(rg_damage_calculate(&phys_skill, &attacker, &defender, divisor,
                                                      &atk_status, &def_status,
                                                      RG_DAMAGE_NO_AFFINITY)),
                  93.75, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(rg_damage_calculate(&magic_skill, &attacker, &defender, divisor,
                                                      &atk_status, &def_status,
                                                      RG_DAMAGE_NO_AFFINITY)),
                  93.75, 0.0001);
}

static void test_damage_affinity(void) {
    rg_skill_def_t skill = make_skill(100.0, 0.0, RG_DAMAGE_PHYSICAL);

    rg_stats_t attacker = rg_stats_make();
    attacker.physical_power = rg_fx_from_double(100.0);
    rg_stats_t defender = rg_stats_make();
    defender.armor = 0;

    rg_fx_t with_affinity =
        rg_damage_calculate(&skill, &attacker, &defender, rg_fx_from_int(100), NULL, NULL,
                            RG_DAMAGE_AFFINITY_MULT);
    RG_CHECK_NEAR(rg_fx_to_double(with_affinity), 120.0, 0.001);
}

static void test_damage_null_safety(void) {
    rg_stats_t attacker = rg_stats_make();
    rg_stats_t defender = rg_stats_make();
    rg_skill_def_t skill = make_skill(100.0, 0.0, RG_DAMAGE_PHYSICAL);

    RG_CHECK_EQ_INT(rg_damage_calculate_raw(NULL, &attacker), 0);
    RG_CHECK_EQ_INT(rg_damage_calculate_raw(&skill, NULL), 0);
    RG_CHECK_EQ_INT(rg_damage_calculate(NULL, &attacker, &defender, rg_fx_from_int(100), NULL, NULL,
                                        RG_DAMAGE_NO_AFFINITY),
                    0);
    RG_CHECK_EQ_INT(rg_damage_calculate(&skill, &attacker, NULL, rg_fx_from_int(100), NULL, NULL,
                                        RG_DAMAGE_NO_AFFINITY),
                    0);
}

int main(void) {
    RG_RUN(test_damage_formulas);
    RG_RUN(test_damage_raw_parts);
    RG_RUN(test_damage_status_multipliers);
    RG_RUN(test_damage_affinity);
    RG_RUN(test_damage_null_safety);
    return rg_test_report();
}
