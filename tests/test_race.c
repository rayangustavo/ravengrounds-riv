#include <string.h>

#include "core/rg_race.h"
#include "tests/rg_test.h"

static void test_race_catalog(void) {
    RG_CHECK_EQ_INT(rg_race_count(), 5);

    const rg_race_def_t *races = rg_race_get_all();
    const char *expected_ids[5] = {"halfling", "dwarf", "human", "elf", "orc"};

    for (int i = 0; i < 5; i++) {
        RG_CHECK_STR_EQ(races[i].id, expected_ids[i]);
        RG_CHECK(races[i].display_name != NULL && strlen(races[i].display_name) > 0);
        RG_CHECK(races[i].title != NULL && strlen(races[i].title) > 0);
        RG_CHECK(races[i].lore != NULL && strlen(races[i].lore) > 0);
        RG_CHECK(races[i].traits_summary != NULL && strlen(races[i].traits_summary) > 0);
        RG_CHECK_EQ_INT(races[i].portrait_index, i);
    }
}

static void test_race_lookups(void) {
    const rg_race_def_t *orc = rg_race_get_by_id("orc");
    RG_CHECK_STR_EQ(orc->display_name, "Orc");
    RG_CHECK_STR_EQ(orc->title, "O Colosso Acorrentado");

    const rg_race_def_t *human = rg_race_get_by_id("human");
    RG_CHECK_STR_EQ(human->display_name, "Humano");

    const rg_race_def_t *dwarf = rg_race_get_by_id("dwarf");
    RG_CHECK_STR_EQ(dwarf->display_name, "Anão");

    // Unknown ID defaults to Human
    const rg_race_def_t *def = rg_race_get_by_id("non_existent");
    RG_CHECK_STR_EQ(def->id, "human");

    // Clamped indices
    RG_CHECK_STR_EQ(rg_race_get_by_index(-5)->id, "halfling");
    RG_CHECK_STR_EQ(rg_race_get_by_index(100)->id, "orc");

    // Index lookup
    RG_CHECK_EQ_INT(rg_race_get_index("dwarf"), 1);
    RG_CHECK_EQ_INT(rg_race_get_index("orc"), 4);
    RG_CHECK_EQ_INT(rg_race_get_index("unknown"), 2);
}

int main(void) {
    RG_RUN(test_race_catalog);
    RG_RUN(test_race_lookups);
    return rg_test_report();
}