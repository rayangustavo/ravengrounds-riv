#ifndef RG_CONFIG_H
#define RG_CONFIG_H

#include <stdbool.h>

#include "core/rg_csv.h"

typedef struct {
    double enemy_base_hp;
    double enemy_base_mp;
    double enemy_base_physical_power;
    double enemy_base_magic_power;
    double enemy_base_armor;
    double enemy_base_magic_resistance;
    double player_level_up_base_hp;
    double player_level_up_scale_hp;
    double player_level_up_base_mp;
    double player_level_up_scale_mp;
    double player_level_up_speed_add;
    int shop_start_sp;
    int shop_refresh_cost;
    int shop_buy_cost;
    int shop_sell_gain;
    double battle_defense_divisor;
} rg_game_config_t;

void rg_game_config_set_defaults(rg_game_config_t *config);
bool rg_game_config_apply(rg_game_config_t *config, const char *key, const char *value);
bool rg_game_config_from_table(const rg_csv_table_t *table, rg_game_config_t *config);

#endif /* RG_CONFIG_H */