#include "gameplay/rg_damage.h"

void rg_damage_calculate_raw_parts(const rg_skill_def_t *skill, const rg_stats_t *attacker_stats,
                                   rg_fx_t *out_physical, rg_fx_t *out_magic) {
    rg_fx_t physical = 0;
    rg_fx_t magic = 0;

    if (skill != NULL && attacker_stats != NULL) {
        rg_fx_t percent = rg_fx_from_int(100);
        physical = rg_fx_mul_fx_div(rg_fx_from_double(skill->physical),
                                    attacker_stats->physical_power, percent);
        magic =
            rg_fx_mul_fx_div(rg_fx_from_double(skill->magic), attacker_stats->magic_power, percent);
    }
    if (out_physical != NULL) {
        *out_physical = physical;
    }
    if (out_magic != NULL) {
        *out_magic = magic;
    }
}

rg_fx_t rg_damage_calculate_raw(const rg_skill_def_t *skill, const rg_stats_t *attacker_stats) {
    rg_fx_t physical = 0;
    rg_fx_t magic = 0;

    rg_damage_calculate_raw_parts(skill, attacker_stats, &physical, &magic);
    return physical + magic;
}

rg_fx_t rg_damage_calculate(const rg_skill_def_t *skill, const rg_stats_t *attacker_stats,
                            const rg_stats_t *defender_stats, rg_fx_t defense_divisor,
                            const rg_status_t *attacker_status, const rg_status_t *defender_status,
                            rg_fx_t affinity_multiplier) {
    if (skill == NULL || attacker_stats == NULL || defender_stats == NULL) {
        return 0;
    }

    rg_fx_t raw = rg_fx_mul(rg_damage_calculate_raw(skill, attacker_stats), affinity_multiplier);
    if (attacker_status != NULL && rg_status_is_weak(attacker_status)) {
        raw = rg_fx_mul_int_div(raw, 3, 4);
    }

    rg_fx_t defense_stat =
        rg_skill_is_physical(skill) ? defender_stats->armor : defender_stats->magic_resistance;
    rg_fx_t denom = defense_stat + defense_divisor;
    rg_fx_t mitigated = raw;
    if (denom > 0) {
        /* raw * (1 - defense / denom) == raw * divisor / denom. */
        mitigated = rg_fx_mul_fx_div(raw, defense_divisor, denom);
    }

    if (defender_status != NULL && rg_status_is_vulnerable(defender_status)) {
        mitigated = rg_fx_mul_int_div(mitigated, 5, 4);
    }
    return mitigated;
}
