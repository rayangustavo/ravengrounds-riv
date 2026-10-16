#include "core/rg_config.h"

#include <stdlib.h>
#include <string.h>

void rg_game_config_set_defaults(rg_game_config_t *config) {
    if (!config) {
        return;
    }
    config->enemy_base_hp = 100.0;
    config->enemy_base_mp = 100.0;
    config->enemy_base_physical_power = 10.0;
    config->enemy_base_magic_power = 10.0;
    config->enemy_base_armor = 5.0;
    config->enemy_base_magic_resistance = 5.0;
    config->player_level_up_base_hp = 450.0;
    config->player_level_up_scale_hp = 50.0;
    config->player_level_up_base_mp = 450.0;
    config->player_level_up_scale_mp = 50.0;
    config->player_level_up_speed_add = 1.0;
    config->shop_start_sp = 10;
    config->shop_refresh_cost = 1;
    config->shop_buy_cost = 3;
    config->shop_sell_gain = 1;
    config->battle_defense_divisor = 100.0;
}

bool rg_game_config_apply(rg_game_config_t *config, const char *key, const char *value) {
    if (!config || !key || !value) {
        return false;
    }

    if (strcmp(key, "enemy_base_HP") == 0) {
        config->enemy_base_hp = strtod(value, NULL);
    } else if (strcmp(key, "enemy_base_MP") == 0) {
        config->enemy_base_mp = strtod(value, NULL);
    } else if (strcmp(key, "enemy_base_physical_power") == 0) {
        config->enemy_base_physical_power = strtod(value, NULL);
    } else if (strcmp(key, "enemy_base_magic_power") == 0) {
        config->enemy_base_magic_power = strtod(value, NULL);
    } else if (strcmp(key, "enemy_base_armor") == 0) {
        config->enemy_base_armor = strtod(value, NULL);
    } else if (strcmp(key, "enemy_base_magic_resistance") == 0) {
        config->enemy_base_magic_resistance = strtod(value, NULL);
    } else if (strcmp(key, "player_level_up_base_HP") == 0) {
        config->player_level_up_base_hp = strtod(value, NULL);
    } else if (strcmp(key, "player_level_up_scale_HP") == 0) {
        config->player_level_up_scale_hp = strtod(value, NULL);
    } else if (strcmp(key, "player_level_up_base_MP") == 0) {
        config->player_level_up_base_mp = strtod(value, NULL);
    } else if (strcmp(key, "player_level_up_scale_MP") == 0) {
        config->player_level_up_scale_mp = strtod(value, NULL);
    } else if (strcmp(key, "player_level_up_speed_add") == 0) {
        config->player_level_up_speed_add = strtod(value, NULL);
    } else if (strcmp(key, "shop_start_sp") == 0) {
        config->shop_start_sp = (int)strtol(value, NULL, 10);
    } else if (strcmp(key, "shop_refresh_cost") == 0) {
        config->shop_refresh_cost = (int)strtol(value, NULL, 10);
    } else if (strcmp(key, "shop_buy_cost") == 0) {
        config->shop_buy_cost = (int)strtol(value, NULL, 10);
    } else if (strcmp(key, "shop_sell_gain") == 0) {
        config->shop_sell_gain = (int)strtol(value, NULL, 10);
    } else if (strcmp(key, "battle_defense_divisor") == 0) {
        config->battle_defense_divisor = strtod(value, NULL);
    } else {
        return false;
    }

    return true;
}

bool rg_game_config_from_table(const rg_csv_table_t *table, rg_game_config_t *config) {
    if (!table || !config) {
        return false;
    }
    rg_game_config_set_defaults(config);

    bool all_ok = true;
    for (int i = 0; i < table->row_count; i++) {
        const rg_csv_row_t *row = &table->rows[i];
        if (row->col_count < 2) {
            all_ok = false;
            continue;
        }
        if (!rg_game_config_apply(config, row->cells[0], row->cells[1])) {
            all_ok = false;
        }
    }
    return all_ok;
}