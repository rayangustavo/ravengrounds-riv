#ifndef RG_DAMAGE_H
#define RG_DAMAGE_H

#include "core/rg_skill.h"
#include "gameplay/rg_fixed.h"
#include "gameplay/rg_stats.h"
#include "gameplay/rg_status.h"

/*
 * Deterministic damage calculations, mirroring the original `Damage`.
 *
 * Skill physical/magic values are percentages of the attacker's power; they are
 * static CSV constants converted to fixed point at the call boundary (ADR-0005).
 * Status pointers may be NULL, matching the original's optional arguments.
 */

/* skill.physical * attacker.physical_power / 100
 * + skill.magic * attacker.magic_power / 100. */
rg_fx_t rg_damage_calculate_raw(const rg_skill_def_t *skill, const rg_stats_t *attacker_stats);

/* The two terms of the sum above, for callers that show the breakdown (the
 * shop's scaling formula). Either out pointer may be NULL. Zero terms when the
 * skill or the stats are missing, matching the sum's own guard. */
void rg_damage_calculate_raw_parts(const rg_skill_def_t *skill, const rg_stats_t *attacker_stats,
                                   rg_fx_t *out_physical, rg_fx_t *out_magic);

/* Full resolution: raw * affinity, then the attacker's Weak (-25%), then
 * defence mitigation, then the defender's Vulnerable (+25%). */
rg_fx_t rg_damage_calculate(const rg_skill_def_t *skill, const rg_stats_t *attacker_stats,
                            const rg_stats_t *defender_stats, rg_fx_t defense_divisor,
                            const rg_status_t *attacker_status, const rg_status_t *defender_status,
                            rg_fx_t affinity_multiplier);

/* Multipliers passed as the last argument: the class-affinity bonus (1.2x) and
 * the neutral default. 1.2 is not exactly representable in binary, so this is
 * the nearest Q16.16 value (relative error ~2.5e-6, far below display precision). */
#define RG_DAMAGE_AFFINITY_MULT ((rg_fx_t)78643)
#define RG_DAMAGE_NO_AFFINITY RG_FX_ONE

#endif /* RG_DAMAGE_H */
