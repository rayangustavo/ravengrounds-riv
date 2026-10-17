#include "gameplay/rg_armor_gen.h"

#include <stdio.h>
#include <string.h>

/* Mirrors `ArmorGenerator.ADJECTIVES`. */
static const char *const RG_ARMOR_ADJECTIVES[] = {"Iron",  "Steel", "Mighty", "Ancient",
                                                  "Royal", "Dark",  "Golden", "Mystic"};

#define RG_ARMOR_ADJECTIVE_COUNT                                                                   \
    ((int)(sizeof(RG_ARMOR_ADJECTIVES) / sizeof(RG_ARMOR_ADJECTIVES[0])))

void rg_armor_gen_roll(rg_rng_t *rng, int level, rg_armor_slot_t slot, rg_armor_t *out) {
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->level = level;
    out->slot = slot;
    out->art_index = rg_rng_range(rng, 0, 2);
    out->total_hp = rg_fx_from_int(rg_rng_range(rng, 1, 5) * 10 * level);
    out->total_mp = rg_fx_from_int(rg_rng_range(rng, 1, 5) * 10 * level);
    out->total_physical_power = rg_fx_from_int(rg_rng_range(rng, 1, 3) * level);
    out->total_magic_power = rg_fx_from_int(rg_rng_range(rng, 1, 3) * level);
    out->total_armor = rg_fx_from_int(rg_rng_range(rng, 1, 2) * level);
    out->total_magic_resistance = rg_fx_from_int(rg_rng_range(rng, 1, 2) * level);
    out->total_speed = rg_fx_from_int(rg_rng_range(rng, 0, 1) * level);
    out->critical_chance = 0;

    int adjective = rg_rng_range(rng, 0, RG_ARMOR_ADJECTIVE_COUNT - 1);
    snprintf(out->display_name, sizeof(out->display_name), "%s %s", RG_ARMOR_ADJECTIVES[adjective],
             rg_armor_slot_name(slot));
}

int rg_armor_gen_roll_choices(rg_rng_t *rng, int level, int count, rg_armor_t *out, int max_items) {
    if (out == NULL || max_items <= 0) {
        return 0;
    }
    int limit = count < max_items ? count : max_items;
    if (limit < 0) {
        limit = 0;
    }
    for (int i = 0; i < limit; i++) {
        /* Mirrors `roll_choices`: pick a slot, then roll one piece into it. */
        int slot = rg_rng_range(rng, 0, RG_ARMOR_SLOT_COUNT - 1);
        rg_armor_gen_roll(rng, level, (rg_armor_slot_t)slot, &out[i]);
    }
    return limit;
}
