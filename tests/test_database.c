#include <string.h>

#include "core/rg_database.h"
#include "tests/rg_test.h"

static void test_database_from_strings(void) {
    const char *cfg = "enemy_base_HP,120.0\n"
                      "shop_start_sp,15\n";

    const char *classes = "# "
                          "id,class_name,HP,MP,physical_power,magic_power,armor,magic_resistance,"
                          "critical_chance,speed,initial_skill,art_x,art_y\n"
                          "0,Warrior,500.0,500.0,11.0,10.0,6.0,6.0,2.0,2.0,5,32,96\n"
                          "1,Mage,100.0,100.0,10.0,13.0,4.0,5.0,3.0,3.0,8,32,128\n";

    const char *skills =
        "# "
        "id,name,physical,magic,mp,damage_type,rank,level,art16_x,art16_y,art_x,art_y,desc_0,desc_"
        "1,desc_2,description_text,number_of_instances,effects,class_id\n"
        "-1,Empty,0.0,0.0,0.0,-1,-1,1,96,112,224,224,-1,-1,0,,0,,-1\n"
        "5,Brutal Strike,100.0,0.0,1.0,0,1,1,64,0,128,0,2,9,0,Executes an aggressive unyielding "
        "cleave.,4,target:bleed:12,0\n"
        "8,Fireball,0.0,110.0,12.0,1,3,1,112,0,224,0,2,16,0,Hurls a roiling sphere of "
        "flame.,4,self:shield:25;target:weak:1,2\n"
        "13,Brutal Strike+,200.0,0.0,1.0,0,1,2,64,16,128,32,2,27,0,Brings down a devastating "
        "blow.,0,target:bleed:24,0\n";

    rg_database_t db;
    bool ok = rg_database_load_from_strings(&db, cfg, classes, skills);
    RG_CHECK(ok);
    RG_CHECK_EQ_INT(db.error_count, 0);

    RG_CHECK_EQ_INT((int)db.config.enemy_base_hp, 120);
    RG_CHECK_EQ_INT(db.config.shop_start_sp, 15);

    RG_CHECK_EQ_INT(rg_database_class_count(&db), 2);
    const rg_class_def_t *warrior = rg_database_get_class(&db, 0);
    RG_CHECK(warrior != NULL);
    RG_CHECK_STR_EQ(warrior->display_name, "Warrior");
    RG_CHECK_EQ_INT(warrior->initial_skill_id, 5);

    RG_CHECK_EQ_INT(db.skill_count, 3); // -1 is skipped
    RG_CHECK(rg_database_has_skill(&db, 5));
    RG_CHECK(rg_database_has_skill(&db, 8));
    RG_CHECK(rg_database_has_skill(&db, 13));
    RG_CHECK(!rg_database_has_skill(&db, -1));

    const rg_skill_def_t *fireball = rg_database_get_skill(&db, 8);
    RG_CHECK(fireball != NULL);
    RG_CHECK_STR_EQ(fireball->display_name, "Fireball");
    RG_CHECK_EQ_INT(fireball->effect_count, 2);
    RG_CHECK(fireball->effects[0].target_self == true);
    RG_CHECK_STR_EQ(fireball->effects[0].effect_type, "shield");
    RG_CHECK_EQ_INT((int)fireball->effects[0].amount, 25);
    RG_CHECK(fireball->effects[1].target_self == false);
    RG_CHECK_STR_EQ(fireball->effects[1].effect_type, "weak");
    RG_CHECK_EQ_INT((int)fireball->effects[1].amount, 1);

    RG_CHECK_EQ_INT(rg_database_base_skill_count(&db), 2);
    const int *base_ids = rg_database_base_skill_ids(&db);
    RG_CHECK_EQ_INT(base_ids[0], 5);
    RG_CHECK_EQ_INT(base_ids[1], 8);
}

static void test_database_fallbacks_and_errors(void) {
    // Missing classes trigger fallback classes
    rg_database_t db;
    bool ok = rg_database_load_from_strings(&db, NULL, "", "");
    RG_CHECK(!ok);
    RG_CHECK(db.error_count > 0);
    RG_CHECK_EQ_INT(rg_database_class_count(&db), 8);
    const rg_class_def_t *c0 = rg_database_get_class(&db, 0);
    RG_CHECK_STR_EQ(c0->display_name, "Warrior");
}

int main(void) {
    RG_RUN(test_database_from_strings);
    RG_RUN(test_database_fallbacks_and_errors);
    return rg_test_report();
}