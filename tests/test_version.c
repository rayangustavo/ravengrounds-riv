#include <string.h>

#include "core/rg_version.h"
#include "tests/rg_test.h"

static void version_string_is_non_empty(void) {
    const char *v = rg_version_string();
    RG_CHECK(v != NULL);
    RG_CHECK(strlen(v) > 0);
    RG_CHECK_STR_EQ(v, RG_VERSION);
}

static void game_name_is_set(void) {
    RG_CHECK(RG_GAME_NAME != NULL);
    RG_CHECK(strlen(RG_GAME_NAME) > 0);
}

int main(void) {
    RG_RUN(version_string_is_non_empty);
    RG_RUN(game_name_is_set);
    return rg_test_report();
}
