#ifndef RG_DATABASE_H
#define RG_DATABASE_H

#include <stdbool.h>

#include "core/rg_class.h"
#include "core/rg_config.h"
#include "core/rg_csv.h"
#include "core/rg_skill.h"

#define RG_DB_MAX_ERRORS 16
#define RG_DB_MAX_ERROR_LEN 128

typedef struct {
    rg_game_config_t config;
    rg_class_def_t classes[RG_MAX_CLASSES];
    int class_count;

    rg_skill_def_t skills[RG_MAX_SKILLS];
    int skill_count;

    int base_skill_ids[RG_MAX_SKILLS];
    int base_skill_count;

    char errors[RG_DB_MAX_ERRORS][RG_DB_MAX_ERROR_LEN];
    int error_count;
} rg_database_t;

void rg_database_init(rg_database_t *db);
void rg_database_add_error(rg_database_t *db, const char *msg);

bool rg_database_load_from_tables(rg_database_t *db, const rg_csv_table_t *config_table,
                                  const rg_csv_table_t *classes_table,
                                  const rg_csv_table_t *skills_table);

bool rg_database_load_from_strings(rg_database_t *db, const char *config_csv,
                                   const char *classes_csv, const char *skills_csv);

bool rg_database_load_from_files(rg_database_t *db, const char *config_path,
                                 const char *classes_path, const char *skills_path);

int rg_database_class_count(const rg_database_t *db);
const rg_class_def_t *rg_database_get_class(const rg_database_t *db, int class_id);

bool rg_database_has_skill(const rg_database_t *db, int skill_id);
const rg_skill_def_t *rg_database_get_skill(const rg_database_t *db, int skill_id);

int rg_database_base_skill_count(const rg_database_t *db);
const int *rg_database_base_skill_ids(const rg_database_t *db);

#endif /* RG_DATABASE_H */