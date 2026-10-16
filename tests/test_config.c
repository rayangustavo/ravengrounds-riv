#include "core/rg_config.h"
#include "core/rg_csv.h"
#include "tests/rg_test.h"

static void test_config_defaults(void) {
    rg_game_config_t config;
    rg_game_config_set_defaults(&config);

    RG_CHECK_EQ_INT((int)config.enemy_base_hp, 100);
    RG_CHECK_EQ_INT((int)config.enemy_base_mp, 100);
    RG_CHECK_EQ_INT((int)config.enemy_base_physical_power, 10);
    RG_CHECK_EQ_INT((int)config.enemy_base_magic_power, 10);
    RG_CHECK_EQ_INT((int)config.enemy_base_armor, 5);
    RG_CHECK_EQ_INT((int)config.enemy_base_magic_resistance, 5);
    RG_CHECK_EQ_INT((int)config.player_level_up_base_hp, 450);
    RG_CHECK_EQ_INT((int)config.player_level_up_scale_hp, 50);
    RG_CHECK_EQ_INT(config.shop_start_sp, 10);
    RG_CHECK_EQ_INT(config.shop_refresh_cost, 1);
    RG_CHECK_EQ_INT(config.shop_buy_cost, 3);
    RG_CHECK_EQ_INT(config.shop_sell_gain, 1);
    RG_CHECK_EQ_INT((int)config.battle_defense_divisor, 100);
}

static void test_config_apply_and_table(void) {
    const char *data = "enemy_base_HP,120.0\n"
                       "shop_start_sp,15\n"
                       "battle_defense_divisor,150.0\n"
                       "unknown_key,999\n";

    rg_csv_table_t table;
    rg_csv_table_init(&table);
    rg_csv_parse_string(&table, data);

    rg_game_config_t config;
    bool ok = rg_game_config_from_table(&table, &config);
    RG_CHECK(!ok); // because unknown_key returned false

    RG_CHECK_EQ_INT((int)config.enemy_base_hp, 120);
    RG_CHECK_EQ_INT(config.shop_start_sp, 15);
    RG_CHECK_EQ_INT((int)config.battle_defense_divisor, 150);
    // Unaltered keys keep default
    RG_CHECK_EQ_INT((int)config.enemy_base_mp, 100);

    rg_csv_table_free(&table);
}

int main(void) {
    RG_RUN(test_config_defaults);
    RG_RUN(test_config_apply_and_table);
    return rg_test_report();
}