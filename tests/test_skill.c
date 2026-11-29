#include <string.h>

#include "core/rg_skill.h"
#include "tests/rg_db.h"
#include "tests/rg_test.h"

static void test_skill_parse_positional_and_conditional_effects(void) {
    rg_skill_effect_t eff[RG_SKILL_MAX_EFFECTS];

    int count = rg_skill_parse_effects(
        "slot0:self:shield:15;slot_last:target:burn:2;if_burn:target:vulnerable:1", eff);
    RG_CHECK_EQ_INT(count, 3);
    RG_CHECK_EQ_INT(eff[0].condition, RG_EFF_COND_SLOT0);
    RG_CHECK(eff[0].target_self);
    RG_CHECK_STR_EQ(eff[0].effect_type, "shield");
    RG_CHECK_EQ_INT((int)eff[0].amount, 15);

    RG_CHECK_EQ_INT(eff[1].condition, RG_EFF_COND_SLOT_LAST);
    RG_CHECK(!eff[1].target_self);
    RG_CHECK_STR_EQ(eff[1].effect_type, "burn");
    RG_CHECK_EQ_INT((int)eff[1].amount, 2);

    RG_CHECK_EQ_INT(eff[2].condition, RG_EFF_COND_IF_BURN);
    RG_CHECK(!eff[2].target_self);
    RG_CHECK_STR_EQ(eff[2].effect_type, "vulnerable");
    RG_CHECK_EQ_INT((int)eff[2].amount, 1);

    count = rg_skill_parse_effects(
        "if_bleed:target:weak:1;if_poison:self:shield:5;if_shield:target:bleed:2;if_weak:target:"
        "poison:1",
        eff);
    RG_CHECK_EQ_INT(count, 4);
    RG_CHECK_EQ_INT(eff[0].condition, RG_EFF_COND_IF_BLEED);
    RG_CHECK_EQ_INT(eff[1].condition, RG_EFF_COND_IF_POISON);
    RG_CHECK_EQ_INT(eff[2].condition, RG_EFF_COND_IF_SHIELD);
    RG_CHECK_EQ_INT(eff[3].condition, RG_EFF_COND_IF_WEAK);

    count = rg_skill_parse_effects("if_vuln:target:burn:3;unknown_cond:self:shield:10", eff);
    RG_CHECK_EQ_INT(count, 1);
    RG_CHECK_EQ_INT(eff[0].condition, RG_EFF_COND_IF_VULN);
}

static void test_skill_upgrade_offset_24(void) {
    rg_database_t db;
    RG_CHECK(rg_test_load_database(&db));
    RG_CHECK_EQ_INT(RG_SKILL_UPGRADE_OFFSET, 24);
    RG_CHECK_EQ_INT(rg_database_base_skill_count(&db), 24);
    for (int id = 1; id <= 24; id++) {
        const rg_skill_def_t *base = rg_database_get_skill(&db, id);
        RG_CHECK(base != NULL);
        RG_CHECK_EQ_INT(rg_skill_upgraded_id(base), id + 24);
        RG_CHECK(rg_database_has_skill(&db, id + 24));
    }
}

int main(void) {
    RG_RUN(test_skill_parse_positional_and_conditional_effects);
    RG_RUN(test_skill_upgrade_offset_24);
    return rg_test_report();
}
