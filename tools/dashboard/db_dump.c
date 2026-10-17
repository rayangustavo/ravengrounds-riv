/*
 * Ground-truth balance dump for the admin dashboard.
 *
 * Links the real `src/core` parser and prints the resulting database as JSON,
 * so the dashboard always shows exactly what the cartridge will see instead of
 * re-implementing the CSV rules in JavaScript. Host-only tool: it is not part
 * of `SOURCES`, so it can never reach the cartridge, and it never includes
 * riv.h (see docs/architecture.md on layering).
 *
 * Usage: db_dump <game_config.csv> <classes.csv> <skills.csv>
 */

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/rg_database.h"

/* Single source of truth for the config keys, mirroring rg_game_config_apply
 * in src/core/rg_config.c. The third flag marks the integer-valued keys. */
#define RG_CFG_LIST(X)                                                                             \
    X(enemy_base_HP, enemy_base_hp, 0)                                                             \
    X(enemy_base_MP, enemy_base_mp, 0)                                                             \
    X(enemy_base_physical_power, enemy_base_physical_power, 0)                                     \
    X(enemy_base_magic_power, enemy_base_magic_power, 0)                                           \
    X(enemy_base_armor, enemy_base_armor, 0)                                                       \
    X(enemy_base_magic_resistance, enemy_base_magic_resistance, 0)                                 \
    X(player_level_up_base_HP, player_level_up_base_hp, 0)                                         \
    X(player_level_up_scale_HP, player_level_up_scale_hp, 0)                                       \
    X(player_level_up_base_MP, player_level_up_base_mp, 0)                                         \
    X(player_level_up_scale_MP, player_level_up_scale_mp, 0)                                       \
    X(player_level_up_speed_add, player_level_up_speed_add, 0)                                     \
    X(shop_start_sp, shop_start_sp, 1)                                                             \
    X(shop_refresh_cost, shop_refresh_cost, 1)                                                     \
    X(shop_buy_cost, shop_buy_cost, 1)                                                             \
    X(shop_sell_gain, shop_sell_gain, 1)                                                           \
    X(battle_defense_divisor, battle_defense_divisor, 0)

#define RG_CFG_COUNT (sizeof(RG_CFG_KEYS) / sizeof(RG_CFG_KEYS[0]))

static const char *const RG_CFG_KEYS[] = {
#define RG_CFG_KEY_STR(name, field, is_int) #name,
    RG_CFG_LIST(RG_CFG_KEY_STR)
#undef RG_CFG_KEY_STR
};

/* Returns the value of config key `idx`, flagging whether it is an integer. */
static double rg_cfg_get(const rg_game_config_t *config, int idx, int *is_int) {
    int n = 0;
#define RG_CFG_ACCESSOR(name, field, is_int_flag)                                                  \
    if (idx == n++) {                                                                              \
        *is_int = (is_int_flag);                                                                   \
        return (double)config->field;                                                              \
    }
    RG_CFG_LIST(RG_CFG_ACCESSOR)
#undef RG_CFG_ACCESSOR
    *is_int = 0;
    return 0.0;
}

static void json_string(FILE *out, const char *text) {
    const unsigned char *cursor = (const unsigned char *)(text ? text : "");
    fputc('"', out);
    for (; *cursor != '\0'; cursor++) {
        switch (*cursor) {
        case '"':
            fputs("\\\"", out);
            break;
        case '\\':
            fputs("\\\\", out);
            break;
        case '\n':
            fputs("\\n", out);
            break;
        case '\r':
            fputs("\\r", out);
            break;
        case '\t':
            fputs("\\t", out);
            break;
        default:
            if (*cursor < 0x20) {
                fprintf(out, "\\u%04x", (unsigned)*cursor);
            } else {
                fputc((int)*cursor, out);
            }
            break;
        }
    }
    fputc('"', out);
}

/* Prints the shortest representation that still round-trips exactly, so the
 * dashboard never displays a value the game would not read back. */
static void json_double(FILE *out, double value) {
    char buffer[40];
    snprintf(buffer, sizeof(buffer), "%.10g", value);
    if (strtod(buffer, NULL) != value) {
        snprintf(buffer, sizeof(buffer), "%.17g", value);
    }
    fputs(buffer, out);
}

static void dump_config(FILE *out, const rg_game_config_t *config) {
    size_t i;
    fputs("[", out);
    for (i = 0; i < RG_CFG_COUNT; i++) {
        int is_int = 0;
        double value = rg_cfg_get(config, (int)i, &is_int);
        fputs(i ? ",{" : "{", out);
        fputs("\"key\":", out);
        json_string(out, RG_CFG_KEYS[i]);
        fputs(",\"value\":", out);
        if (is_int) {
            fprintf(out, "%d", (int)value);
        } else {
            json_double(out, value);
        }
        fprintf(out, ",\"type\":\"%s\"}", is_int ? "int" : "double");
    }
    fputs("]", out);
}

static void dump_class(FILE *out, const rg_class_def_t *c) {
    fputs("{\"id\":", out);
    fprintf(out, "%d,\"name\":", c->id);
    json_string(out, c->display_name);
    fputs(",\"hp\":", out);
    json_double(out, c->hp);
    fputs(",\"mp\":", out);
    json_double(out, c->mp);
    fputs(",\"physical_power\":", out);
    json_double(out, c->physical_power);
    fputs(",\"magic_power\":", out);
    json_double(out, c->magic_power);
    fputs(",\"armor\":", out);
    json_double(out, c->armor);
    fputs(",\"magic_resistance\":", out);
    json_double(out, c->magic_resistance);
    fputs(",\"critical_chance\":", out);
    json_double(out, c->critical_chance);
    fputs(",\"speed\":", out);
    json_double(out, c->speed);
    fprintf(out, ",\"initial_skill\":%d,\"art_x\":%d,\"art_y\":%d}", c->initial_skill_id, c->art_x,
            c->art_y);
}

static void dump_skill(FILE *out, const rg_skill_def_t *s) {
    int i;
    const char *sep = "";
    fputs("{\"id\":", out);
    fprintf(out, "%d,\"name\":", s->id);
    json_string(out, s->display_name);
    fputs(",\"physical\":", out);
    json_double(out, s->physical);
    fputs(",\"magic\":", out);
    json_double(out, s->magic);
    fputs(",\"mp\":", out);
    json_double(out, s->mp_cost);
    fprintf(out,
            ",\"damage_type\":%d,\"rank\":%d,\"tier\":%d,\"level\":%d,\"art16_x\":%d,\"art16_y\":%d,"
            "\"art_x\":%d,\"art_y\":%d,",
            (int)s->damage_type, s->rank, s->tier, s->level, s->art16_x, s->art16_y, s->art_x,
            s->art_y);

    fputs("\"description_ids\":[", out);
    fprintf(out, "%d,%d,%d],\"description\":", s->description_ids[0], s->description_ids[1],
            s->description_ids[2]);
    json_string(out, s->description);
    fprintf(out, ",\"number_of_instances\":%d,\"effects\":[", s->pool_copies);

    for (i = 0; i < s->effect_count; i++) {
        fputs(sep, out);
        fprintf(out, "{\"self\":%s,\"type\":", s->effects[i].target_self ? "true" : "false");
        json_string(out, s->effects[i].effect_type);
        fputs(",\"amount\":", out);
        json_double(out, s->effects[i].amount);
        fputc('}', out);
        sep = ",";
    }
    fputs("],\"raw_effects\":", out);
    json_string(out, s->raw_effects);
    fprintf(out, ",\"class_id\":%d}", s->class_id);
}

int main(int argc, char **argv) {
    rg_database_t db;
    int i;
    const char *sep = "";

    /* Keep JSON numeric output locale-independent on every host. */
    setlocale(LC_NUMERIC, "C");

    if (argc != 4) {
        fprintf(stderr, "usage: %s <game_config.csv> <classes.csv> <skills.csv>\n", argv[0]);
        return 2;
    }

    rg_database_init(&db);
    (void)rg_database_load_from_files(&db, argv[1], argv[2], argv[3]);

    fputs("{\"ok\":", stdout);
    fputs(db.error_count == 0 ? "true" : "false", stdout);
    fprintf(stdout, ",\"error_count\":%d,\"errors\":[", db.error_count);
    for (i = 0; i < db.error_count; i++) {
        fputs(sep, stdout);
        json_string(stdout, db.errors[i]);
        sep = ",";
    }
    fputs("],\"config\":", stdout);
    dump_config(stdout, &db.config);

    fputs(",\"classes\":[", stdout);
    for (i = 0; i < db.class_count; i++) {
        if (i) {
            fputc(',', stdout);
        }
        dump_class(stdout, &db.classes[i]);
    }

    fputs("],\"skills\":[", stdout);
    for (i = 0; i < db.skill_count; i++) {
        if (i) {
            fputc(',', stdout);
        }
        dump_skill(stdout, &db.skills[i]);
    }

    fputs("],\"base_skill_ids\":[", stdout);
    for (i = 0; i < db.base_skill_count; i++) {
        fprintf(stdout, "%s%d", i ? "," : "", db.base_skill_ids[i]);
    }
    fputs("]}\n", stdout);

    return 0;
}
