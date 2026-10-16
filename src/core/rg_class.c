#include "core/rg_class.h"

#include <stdlib.h>
#include <string.h>

bool rg_class_from_row(const rg_csv_row_t *row, rg_class_def_t *out_class) {
    if (!row || !out_class || row->col_count < RG_CLASS_COLUMN_COUNT) {
        return false;
    }

    out_class->id = (int)strtol(row->cells[0], NULL, 10);

    strncpy(out_class->display_name, row->cells[1], sizeof(out_class->display_name) - 1);
    out_class->display_name[sizeof(out_class->display_name) - 1] = '\0';

    out_class->hp = strtod(row->cells[2], NULL);
    out_class->mp = strtod(row->cells[3], NULL);
    out_class->physical_power = strtod(row->cells[4], NULL);
    out_class->magic_power = strtod(row->cells[5], NULL);
    out_class->armor = strtod(row->cells[6], NULL);
    out_class->magic_resistance = strtod(row->cells[7], NULL);
    out_class->critical_chance = strtod(row->cells[8], NULL);
    out_class->speed = strtod(row->cells[9], NULL);

    out_class->initial_skill_id = (int)strtol(row->cells[10], NULL, 10);
    out_class->art_x = (int)strtol(row->cells[11], NULL, 10);
    out_class->art_y = (int)strtol(row->cells[12], NULL, 10);

    return true;
}

rg_stat_bonus_t rg_class_get_bonus_stats(int class_id) {
    rg_stat_bonus_t b = {0};
    switch (class_id) {
    case 0: // Warrior
        b.hp = 40.0;
        b.physical_power = 3.0;
        b.armor = 2.0;
        break;
    case 1: // Witchcraft
        b.hp = 20.0;
        b.mp = 25.0;
        b.magic_power = 3.0;
        b.armor = 2.0;
        break;
    case 2: // Mage
        b.mp = 35.0;
        b.magic_power = 4.0;
        b.magic_resistance = 1.0;
        b.critical_chance = 1.0;
        break;
    case 3: // Rogue
        b.hp = 20.0;
        b.physical_power = 3.0;
        b.critical_chance = 3.0;
        b.speed = 2.0;
        break;
    case 4: // Archer
        b.hp = 15.0;
        b.physical_power = 3.0;
        b.armor = 1.0;
        b.critical_chance = 2.0;
        b.speed = 2.0;
        break;
    case 5: // Guardian
        b.hp = 50.0;
        b.physical_power = 1.0;
        b.armor = 4.0;
        b.magic_resistance = 2.0;
        break;
    case 6: // Druid
        b.hp = 35.0;
        b.mp = 15.0;
        b.physical_power = 2.0;
        b.magic_power = 2.0;
        b.armor = 1.0;
        b.magic_resistance = 1.0;
        break;
    case 7: // Priest
        b.hp = 25.0;
        b.mp = 25.0;
        b.physical_power = 2.0;
        b.magic_power = 2.0;
        b.armor = 1.0;
        b.magic_resistance = 2.0;
        break;
    default:
        b.hp = 20.0;
        b.mp = 20.0;
        b.physical_power = 1.0;
        b.magic_power = 1.0;
        b.armor = 1.0;
        b.magic_resistance = 1.0;
        break;
    }
    return b;
}