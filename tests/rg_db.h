#ifndef RG_TEST_DB_H
#define RG_TEST_DB_H

/*
 * Test helper: loads the shipped balance data into a database, tolerating the
 * two working directories native tests run from (the repository root and the
 * `tests/` directory).
 */

#include <stdbool.h>

#include "core/rg_database.h"

static inline bool rg_test_load_database(rg_database_t *db) {
    rg_database_init(db);
    if (rg_database_load_from_files(db, "assets/data/game_config.csv", "assets/data/classes.csv",
                                    "assets/data/skills.csv")) {
        return true;
    }
    rg_database_init(db);
    return rg_database_load_from_files(db, "../assets/data/game_config.csv",
                                       "../assets/data/classes.csv",
                                       "../assets/data/skills.csv");
}

#endif /* RG_TEST_DB_H */
