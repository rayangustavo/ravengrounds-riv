#include "gameplay/rg_status.h"
#include "tests/rg_test.h"

static rg_stats_t stats_with_hp(double hp) {
    rg_stats_t stats = rg_stats_make();
    stats.hp = rg_fx_from_double(hp);
    return stats;
}

static void test_status_shield_absorption(void) {
    rg_status_t status = rg_status_make();
    RG_CHECK(!rg_status_has_shield(&status));
    RG_CHECK_EQ_INT(status.shield_value, 0);

    /* Negative shield clamps to 0 (no stack added). */
    rg_status_apply_effect(&status, "shield", rg_fx_from_double(-10.0));
    RG_CHECK_NEAR(rg_fx_to_double(status.shield_value), 0.0, 0.0001);

    rg_status_apply_effect(&status, "shield", rg_fx_from_double(30.0));
    RG_CHECK(rg_status_has_shield(&status));
    rg_status_apply_effect(&status, "shield", rg_fx_from_double(20.0));
    RG_CHECK_NEAR(rg_fx_to_double(status.shield_value), 50.0, 0.0001);

    /* Zero and negative incoming damage pass through untouched. */
    rg_status_absorb_t zero = rg_status_absorb_damage(&status, 0);
    RG_CHECK_NEAR(rg_fx_to_double(zero.absorbed), 0.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(zero.remaining_damage), 0.0, 0.0001);
    RG_CHECK(!zero.shield_broke);
    RG_CHECK_NEAR(rg_fx_to_double(status.shield_value), 50.0, 0.0001);

    rg_status_absorb_t negative = rg_status_absorb_damage(&status, rg_fx_from_double(-15.0));
    RG_CHECK_NEAR(rg_fx_to_double(negative.absorbed), 0.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(negative.remaining_damage), -15.0, 0.0001);
    RG_CHECK(!negative.shield_broke);
    RG_CHECK_NEAR(rg_fx_to_double(status.shield_value), 50.0, 0.0001);

    /* Partial absorption. */
    rg_status_absorb_t partial = rg_status_absorb_damage(&status, rg_fx_from_double(20.0));
    RG_CHECK_NEAR(rg_fx_to_double(partial.absorbed), 20.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(partial.remaining_damage), 0.0, 0.0001);
    RG_CHECK(!partial.shield_broke);
    RG_CHECK_NEAR(rg_fx_to_double(status.shield_value), 30.0, 0.0001);

    /* Exact break. */
    status.shield_value = rg_fx_from_double(20.0);
    rg_status_absorb_t exact = rg_status_absorb_damage(&status, rg_fx_from_double(20.0));
    RG_CHECK_NEAR(rg_fx_to_double(exact.absorbed), 20.0, 0.0001);
    RG_CHECK(exact.shield_broke);
    RG_CHECK(!rg_status_has_shield(&status));

    /* Damage against empty shield. */
    rg_status_absorb_t empty = rg_status_absorb_damage(&status, rg_fx_from_double(15.0));
    RG_CHECK_NEAR(rg_fx_to_double(empty.absorbed), 0.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(empty.remaining_damage), 15.0, 0.0001);
    RG_CHECK(!empty.shield_broke);

    /* Over-damage breaks the shield with leftover damage. */
    rg_status_apply_effect(&status, "shield", rg_fx_from_double(12.0));
    rg_status_absorb_t over = rg_status_absorb_damage(&status, rg_fx_from_double(30.0));
    RG_CHECK_NEAR(rg_fx_to_double(over.absorbed), 12.0, 0.0001);
    RG_CHECK_NEAR(rg_fx_to_double(over.remaining_damage), 18.0, 0.0001);
    RG_CHECK(over.shield_broke);
    RG_CHECK_NEAR(rg_fx_to_double(status.shield_value), 0.0, 0.0001);
}

static void test_status_turn_start_burn_and_mitigation(void) {
    rg_status_t status = rg_status_make();
    rg_stats_t stats = stats_with_hp(100.0);
    stats.magic_resistance = 0;

    rg_status_event_t events[RG_STATUS_MAX_EVENTS];

    /* 0% mitigation: 10 stacks -> 10 damage, stacks halve to 5. */
    rg_status_apply_effect(&status, "burn", rg_fx_from_double(10.0));
    RG_CHECK_EQ_INT(rg_status_tick_turn_start(&status, &stats, rg_fx_from_int(100), events), 1);
    RG_CHECK_EQ_INT(events[0].type, RG_STATUS_EVENT_BURN_TICK);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 90.0, 0.0001);
    RG_CHECK_EQ_INT(status.burn_stacks, 5);

    /* 50% mitigation: 5 stacks -> 2.5 damage, stacks floor(5/2) = 2. */
    stats.magic_resistance = rg_fx_from_double(100.0);
    RG_CHECK_EQ_INT(rg_status_tick_turn_start(&status, &stats, rg_fx_from_int(100), events), 1);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 87.5, 0.0001);
    RG_CHECK_EQ_INT(status.burn_stacks, 2);

    RG_CHECK_EQ_INT(rg_status_tick_turn_start(&status, &stats, rg_fx_from_int(100), events), 1);
    RG_CHECK_EQ_INT(status.burn_stacks, 1);
    RG_CHECK_EQ_INT(rg_status_tick_turn_start(&status, &stats, rg_fx_from_int(100), events), 1);
    RG_CHECK_EQ_INT(status.burn_stacks, 0);

    /* Minimum of 1 damage even against extreme resistance. */
    rg_status_apply_effect(&status, "burn", rg_fx_from_double(4.0));
    stats.magic_resistance = rg_fx_from_double(10000.0);
    rg_fx_t hp_before = stats.hp;
    rg_status_tick_turn_start(&status, &stats, rg_fx_from_int(100), events);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp - hp_before), -1.0, 0.0001);

    /* No burn, no shield -> no events. */
    status.burn_stacks = 0;
    status.shield_value = 0;
    RG_CHECK_EQ_INT(rg_status_tick_turn_start(&status, &stats, rg_fx_from_int(100), events), 0);
}

static void test_status_turn_start_shield_expiration(void) {
    rg_status_t status = rg_status_make();
    rg_stats_t stats = stats_with_hp(80.0);
    rg_status_event_t events[RG_STATUS_MAX_EVENTS];

    rg_status_apply_effect(&status, "shield", rg_fx_from_double(45.0));
    RG_CHECK(rg_status_has_shield(&status));

    RG_CHECK_EQ_INT(rg_status_tick_turn_start(&status, &stats, rg_fx_from_int(100), events), 1);
    RG_CHECK_EQ_INT(events[0].type, RG_STATUS_EVENT_SHIELD_EXPIRED);
    RG_CHECK_NEAR(rg_fx_to_double(events[0].amount), 45.0, 0.0001);
    RG_CHECK(!rg_status_has_shield(&status));
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 80.0, 0.0001);
}

static void test_status_bleed_on_attack(void) {
    rg_status_t status = rg_status_make();
    rg_stats_t stats = stats_with_hp(60.0);
    stats.armor = 0;
    rg_status_event_t event;

    /* No stacks -> no trigger. */
    RG_CHECK(!rg_status_trigger_on_attack(&status, &stats, rg_fx_from_int(100), &event));
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 60.0, 0.0001);

    /* 0% armour: 5 stacks -> 5 damage, one stack consumed. */
    rg_status_apply_effect(&status, "bleed", rg_fx_from_double(5.0));
    RG_CHECK(rg_status_trigger_on_attack(&status, &stats, rg_fx_from_int(100), &event));
    RG_CHECK_EQ_INT(event.type, RG_STATUS_EVENT_BLEED_TRIGGER);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 55.0, 0.0001);
    RG_CHECK_EQ_INT(status.bleed_stacks, 4);

    /* 50% armour: 4 stacks -> 2 damage. */
    stats.armor = rg_fx_from_double(100.0);
    rg_status_trigger_on_attack(&status, &stats, rg_fx_from_int(100), &event);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 53.0, 0.0001);
    RG_CHECK_EQ_INT(status.bleed_stacks, 3);

    /* Minimum of 1 damage against extreme armour. */
    stats.armor = rg_fx_from_double(10000.0);
    rg_fx_t hp_before = stats.hp;
    rg_status_trigger_on_attack(&status, &stats, rg_fx_from_int(100), &event);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp - hp_before), -1.0, 0.0001);
    RG_CHECK_EQ_INT(status.bleed_stacks, 2);
}

static void test_status_turn_end_poison(void) {
    rg_status_t status = rg_status_make();
    rg_stats_t stats = stats_with_hp(50.0);
    stats.armor = rg_fx_from_double(9999.0);
    stats.magic_resistance = rg_fx_from_double(9999.0);
    rg_status_event_t events[RG_STATUS_MAX_EVENTS];

    rg_status_apply_effect(&status, "poison", rg_fx_from_double(3.0));

    RG_CHECK_EQ_INT(rg_status_tick_turn_end(&status, &stats, events), 1);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 47.0, 0.0001);
    RG_CHECK_EQ_INT(status.poison_stacks, 2);

    RG_CHECK_EQ_INT(rg_status_tick_turn_end(&status, &stats, events), 1);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 45.0, 0.0001);
    RG_CHECK_EQ_INT(status.poison_stacks, 1);

    RG_CHECK_EQ_INT(rg_status_tick_turn_end(&status, &stats, events), 1);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 44.0, 0.0001);
    RG_CHECK_EQ_INT(status.poison_stacks, 0);

    RG_CHECK_EQ_INT(rg_status_tick_turn_end(&status, &stats, events), 0);
    RG_CHECK_NEAR(rg_fx_to_double(stats.hp), 44.0, 0.0001);
}

static void test_status_weak_vulnerable_durations(void) {
    rg_status_t status = rg_status_make();
    rg_stats_t stats = rg_stats_make();
    rg_status_event_t events[RG_STATUS_MAX_EVENTS];

    rg_status_apply_effect(&status, "weak", rg_fx_from_double(1.0));
    rg_status_apply_effect(&status, "weak", rg_fx_from_double(2.0));
    RG_CHECK_EQ_INT(status.weak_turns, 3);

    RG_CHECK_EQ_INT(rg_status_tick_turn_end(&status, &stats, events), 0);
    RG_CHECK_EQ_INT(status.weak_turns, 2);
    RG_CHECK(rg_status_is_weak(&status));

    RG_CHECK_EQ_INT(rg_status_tick_turn_end(&status, &stats, events), 0);
    RG_CHECK_EQ_INT(status.weak_turns, 1);

    RG_CHECK_EQ_INT(rg_status_tick_turn_end(&status, &stats, events), 1);
    RG_CHECK_EQ_INT(status.weak_turns, 0);
    RG_CHECK(!rg_status_is_weak(&status));
    RG_CHECK_EQ_INT(events[0].type, RG_STATUS_EVENT_WEAK_EXPIRED);

    /* Vulnerable decays (and expires) the same way. */
    rg_status_apply_effect(&status, "vulnerable", rg_fx_from_double(1.0));
    RG_CHECK(rg_status_is_vulnerable(&status));
    RG_CHECK_EQ_INT(rg_status_tick_turn_end(&status, &stats, events), 1);
    RG_CHECK_EQ_INT(events[0].type, RG_STATUS_EVENT_VULNERABLE_EXPIRED);
    RG_CHECK(!rg_status_is_vulnerable(&status));
}

static void test_status_case_insensitive_and_unknown(void) {
    rg_status_t status = rg_status_make();

    rg_status_apply_effect(&status, "Poison", rg_fx_from_double(5.0));
    RG_CHECK_EQ_INT(status.poison_stacks, 5);
    rg_status_apply_effect(&status, "VULNERABLE", rg_fx_from_double(2.0));
    RG_CHECK_EQ_INT(status.vulnerable_turns, 2);

    /* Unknown types are ignored, not crashing. */
    rg_status_apply_effect(&status, "frostbite", rg_fx_from_double(3.0));
    rg_status_apply_effect(&status, "", rg_fx_from_double(3.0));
    RG_CHECK_EQ_INT(status.burn_stacks, 0);
    RG_CHECK_EQ_INT(status.bleed_stacks, 0);
}

static void test_status_reset_clears_all(void) {
    rg_status_t status = rg_status_make();
    rg_status_apply_effect(&status, "shield", rg_fx_from_double(25.0));
    rg_status_apply_effect(&status, "burn", rg_fx_from_double(10.0));
    rg_status_apply_effect(&status, "bleed", rg_fx_from_double(6.0));
    rg_status_apply_effect(&status, "poison", rg_fx_from_double(4.0));
    rg_status_apply_effect(&status, "vulnerable", rg_fx_from_double(3.0));
    rg_status_apply_effect(&status, "weak", rg_fx_from_double(2.0));

    rg_status_reset(&status);
    RG_CHECK_EQ_INT(status.shield_value, 0);
    RG_CHECK_EQ_INT(status.burn_stacks, 0);
    RG_CHECK_EQ_INT(status.bleed_stacks, 0);
    RG_CHECK_EQ_INT(status.poison_stacks, 0);
    RG_CHECK_EQ_INT(status.vulnerable_turns, 0);
    RG_CHECK_EQ_INT(status.weak_turns, 0);
    RG_CHECK(!rg_status_has_shield(&status));
    RG_CHECK(!rg_status_is_vulnerable(&status));
    RG_CHECK(!rg_status_is_weak(&status));
}

int main(void) {
    RG_RUN(test_status_shield_absorption);
    RG_RUN(test_status_turn_start_burn_and_mitigation);
    RG_RUN(test_status_turn_start_shield_expiration);
    RG_RUN(test_status_bleed_on_attack);
    RG_RUN(test_status_turn_end_poison);
    RG_RUN(test_status_weak_vulnerable_durations);
    RG_RUN(test_status_case_insensitive_and_unknown);
    RG_RUN(test_status_reset_clears_all);
    return rg_test_report();
}
