#include "core/rg_database.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *s_fallback_class_names[8] = {"Warrior", "Witchcraft", "Mage",  "Rogue",
                                                "Archer",  "Guardian",   "Druid", "Priest"};
static const int s_fallback_class_arts[8][2] = {{32, 96}, {0, 128},  {32, 128}, {96, 0},
                                                {64, 0},  {128, 32}, {64, 128}, {32, 64}};
static const int s_fallback_class_skills[8] = {5, 7, 8, 3, 1, 2, 2, 2};

void rg_database_init(rg_database_t *db) {
    if (!db)
        return;
    memset(db, 0, sizeof(*db));
    rg_game_config_set_defaults(&db->config);
}

void rg_database_add_error(rg_database_t *db, const char *msg) {
    if (!db || !msg || db->error_count >= RG_DB_MAX_ERRORS) {
        return;
    }
    strncpy(db->errors[db->error_count], msg, RG_DB_MAX_ERROR_LEN - 1);
    db->errors[db->error_count][RG_DB_MAX_ERROR_LEN - 1] = '\0';
    db->error_count++;
}

static void load_fallback_classes(rg_database_t *db) {
    db->class_count = 8;
    for (int i = 0; i < 8; i++) {
        rg_class_def_t *c = &db->classes[i];
        memset(c, 0, sizeof(*c));
        c->id = i;
        strncpy(c->display_name, s_fallback_class_names[i], sizeof(c->display_name) - 1);
        c->art_x = s_fallback_class_arts[i][0];
        c->art_y = s_fallback_class_arts[i][1];
        c->initial_skill_id = s_fallback_class_skills[i];
    }
}

static void load_classes(rg_database_t *db, const rg_csv_table_t *table) {
    if (!table) {
        rg_database_add_error(db, "classes: table is null");
        load_fallback_classes(db);
        return;
    }

    rg_class_def_t temp_by_id[RG_MAX_CLASSES];
    bool has_id[RG_MAX_CLASSES] = {false};
    int max_id = -1;

    for (int i = 0; i < table->row_count; i++) {
        const rg_csv_row_t *row = &table->rows[i];
        if (row->col_count < RG_CLASS_COLUMN_COUNT) {
            char msg[128];
            snprintf(msg, sizeof(msg), "classes: expected %d columns, got %d",
                     RG_CLASS_COLUMN_COUNT, row->col_count);
            rg_database_add_error(db, msg);
            continue;
        }

        rg_class_def_t def;
        if (!rg_class_from_row(row, &def)) {
            continue;
        }

        if (def.id < 0 || def.id >= RG_MAX_CLASSES) {
            char msg[128];
            snprintf(msg, sizeof(msg), "classes: id %d out of bounds", def.id);
            rg_database_add_error(db, msg);
            continue;
        }

        if (has_id[def.id]) {
            char msg[128];
            snprintf(msg, sizeof(msg), "classes: duplicated id %d", def.id);
            rg_database_add_error(db, msg);
            continue;
        }

        has_id[def.id] = true;
        temp_by_id[def.id] = def;
        if (def.id > max_id) {
            max_id = def.id;
        }
    }

    int count = max_id + 1;
    bool contiguous = true;
    for (int i = 0; i < count; i++) {
        if (!has_id[i]) {
            char msg[128];
            snprintf(msg, sizeof(msg), "classes: ids must be contiguous from 0; missing id %d", i);
            rg_database_add_error(db, msg);
            contiguous = false;
            break;
        }
    }

    if (!contiguous || count == 0) {
        rg_database_add_error(db,
                              "classes: no valid class loaded, using built-in fallback classes");
        load_fallback_classes(db);
    } else {
        db->class_count = count;
        for (int i = 0; i < count; i++) {
            db->classes[i] = temp_by_id[i];
        }
    }
}

static void load_skills(rg_database_t *db, const rg_csv_table_t *table) {
    if (!table) {
        rg_database_add_error(db, "skills: table is null");
        return;
    }

    for (int i = 0; i < table->row_count; i++) {
        const rg_csv_row_t *row = &table->rows[i];
        if (row->col_count < RG_SKILL_COLUMN_COUNT) {
            char msg[128];
            snprintf(msg, sizeof(msg), "skills: expected %d columns, got %d", RG_SKILL_COLUMN_COUNT,
                     row->col_count);
            rg_database_add_error(db, msg);
            continue;
        }

        rg_skill_def_t skill;
        if (!rg_skill_from_row(row, &skill)) {
            continue;
        }

        if (skill.id == RG_SKILL_EMPTY_ID) {
            continue; // Placeholder row describing empty slot
        }

        if (skill.id <= 0 || rg_database_has_skill(db, skill.id)) {
            char msg[128];
            snprintf(msg, sizeof(msg), "skills: invalid or duplicated id %d", skill.id);
            rg_database_add_error(db, msg);
            continue;
        }

        if (db->skill_count < RG_MAX_SKILLS) {
            db->skills[db->skill_count++] = skill;
        }
    }

    // Sort skills by id ascending (insertion sort for small N)
    for (int i = 1; i < db->skill_count; i++) {
        rg_skill_def_t key = db->skills[i];
        int j = i - 1;
        while (j >= 0 && db->skills[j].id > key.id) {
            db->skills[j + 1] = db->skills[j];
            j--;
        }
        db->skills[j + 1] = key;
    }

    // Build base skill ids
    db->base_skill_count = 0;
    for (int i = 0; i < db->skill_count; i++) {
        if (rg_skill_is_base_skill(&db->skills[i])) {
            db->base_skill_ids[db->base_skill_count++] = db->skills[i].id;
        }
    }

    // Validate that initial skill for each class exists
    for (int i = 0; i < db->class_count; i++) {
        if (!rg_database_has_skill(db, db->classes[i].initial_skill_id)) {
            char msg[128];
            snprintf(msg, sizeof(msg), "classes: '%s' has unknown initial skill %d",
                     db->classes[i].display_name, db->classes[i].initial_skill_id);
            rg_database_add_error(db, msg);
        }
    }
}

bool rg_database_load_from_tables(rg_database_t *db, const rg_csv_table_t *config_table,
                                  const rg_csv_table_t *classes_table,
                                  const rg_csv_table_t *skills_table) {
    if (!db)
        return false;

    if (config_table) {
        rg_game_config_from_table(config_table, &db->config);
    }
    load_classes(db, classes_table);
    load_skills(db, skills_table);

    return db->error_count == 0;
}

bool rg_database_load_from_strings(rg_database_t *db, const char *config_csv,
                                   const char *classes_csv, const char *skills_csv) {
    if (!db)
        return false;
    rg_database_init(db);

    rg_csv_table_t cfg_tbl, cls_tbl, skl_tbl;
    rg_csv_table_init(&cfg_tbl);
    rg_csv_table_init(&cls_tbl);
    rg_csv_table_init(&skl_tbl);

    if (config_csv)
        rg_csv_parse_string(&cfg_tbl, config_csv);
    if (classes_csv)
        rg_csv_parse_string(&cls_tbl, classes_csv);
    if (skills_csv)
        rg_csv_parse_string(&skl_tbl, skills_csv);

    bool ok = rg_database_load_from_tables(db, &cfg_tbl, &cls_tbl, &skl_tbl);

    rg_csv_table_free(&cfg_tbl);
    rg_csv_table_free(&cls_tbl);
    rg_csv_table_free(&skl_tbl);
    return ok;
}

bool rg_database_load_from_files(rg_database_t *db, const char *config_path,
                                 const char *classes_path, const char *skills_path) {
    if (!db)
        return false;
    rg_database_init(db);

    rg_csv_table_t cfg_tbl, cls_tbl, skl_tbl;
    rg_csv_table_init(&cfg_tbl);
    rg_csv_table_init(&cls_tbl);
    rg_csv_table_init(&skl_tbl);

    if (config_path && !rg_csv_parse_file(&cfg_tbl, config_path)) {
        rg_database_add_error(db, "database: failed to read config file");
    }
    if (classes_path && !rg_csv_parse_file(&cls_tbl, classes_path)) {
        rg_database_add_error(db, "database: failed to read classes file");
    }
    if (skills_path && !rg_csv_parse_file(&skl_tbl, skills_path)) {
        rg_database_add_error(db, "database: failed to read skills file");
    }

    bool ok = rg_database_load_from_tables(db, &cfg_tbl, &cls_tbl, &skl_tbl);

    rg_csv_table_free(&cfg_tbl);
    rg_csv_table_free(&cls_tbl);
    rg_csv_table_free(&skl_tbl);
    return ok;
}

int rg_database_class_count(const rg_database_t *db) { return db ? db->class_count : 0; }

const rg_class_def_t *rg_database_get_class(const rg_database_t *db, int class_id) {
    if (!db || class_id < 0 || class_id >= db->class_count) {
        return NULL;
    }
    return &db->classes[class_id];
}

bool rg_database_has_skill(const rg_database_t *db, int skill_id) {
    return rg_database_get_skill(db, skill_id) != NULL;
}

const rg_skill_def_t *rg_database_get_skill(const rg_database_t *db, int skill_id) {
    if (!db || skill_id <= 0) {
        return NULL;
    }
    for (int i = 0; i < db->skill_count; i++) {
        if (db->skills[i].id == skill_id) {
            return &db->skills[i];
        }
    }
    return NULL;
}

int rg_database_base_skill_count(const rg_database_t *db) { return db ? db->base_skill_count : 0; }

const int *rg_database_base_skill_ids(const rg_database_t *db) {
    return db ? db->base_skill_ids : NULL;
}