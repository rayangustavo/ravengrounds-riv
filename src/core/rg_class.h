#ifndef RG_CLASS_H
#define RG_CLASS_H

#include <stdbool.h>

#include "core/rg_csv.h"

#define RG_CLASS_COLUMN_COUNT 13
#define RG_MAX_CLASSES 16
#define RG_CLASS_NAME_MAX 32

typedef struct {
    int id;
    char display_name[RG_CLASS_NAME_MAX];
    double hp;
    double mp;
    double physical_power;
    double magic_power;
    double armor;
    double magic_resistance;
    double critical_chance;
    double speed;
    int initial_skill_id;
    int art_x;
    int art_y;
} rg_class_def_t;

typedef struct {
    double hp;
    double mp;
    double physical_power;
    double magic_power;
    double armor;
    double magic_resistance;
    double critical_chance;
    double speed;
} rg_stat_bonus_t;

bool rg_class_from_row(const rg_csv_row_t *row, rg_class_def_t *out_class);
rg_stat_bonus_t rg_class_get_bonus_stats(int class_id);

#endif /* RG_CLASS_H */