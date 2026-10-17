#include "gameplay/rg_status.h"

#include <string.h>

rg_status_t rg_status_make(void) {
    rg_status_t status;
    status.burn_stacks = 0;
    status.poison_stacks = 0;
    status.bleed_stacks = 0;
    status.shield_value = 0;
    status.vulnerable_turns = 0;
    status.weak_turns = 0;
    return status;
}

void rg_status_reset(rg_status_t *status) { *status = rg_status_make(); }

bool rg_status_is_weak(const rg_status_t *status) { return status->weak_turns > 0; }

bool rg_status_is_vulnerable(const rg_status_t *status) { return status->vulnerable_turns > 0; }

bool rg_status_has_shield(const rg_status_t *status) { return status->shield_value > 0; }

static bool rg_status_type_is(const char *type, const char *expected) {
    for (; *type != '\0' && *expected != '\0'; type++, expected++) {
        char a = *type;
        char b = *expected;
        if (a >= 'A' && a <= 'Z') {
            a = (char)(a - 'A' + 'a');
        }
        if (a != b) {
            return false;
        }
    }
    return *type == '\0' && *expected == '\0';
}

void rg_status_apply_effect(rg_status_t *status, const char *type, rg_fx_t amount) {
    if (type == NULL) {
        return;
    }
    /* Mirrors `max(1, int(amount))`: truncating conversion, then floor of 1. */
    int stacks = (int)(amount / RG_FX_ONE);
    if (stacks < 1) {
        stacks = 1;
    }

    if (rg_status_type_is(type, "burn")) {
        status->burn_stacks += stacks;
    } else if (rg_status_type_is(type, "poison")) {
        status->poison_stacks += stacks;
    } else if (rg_status_type_is(type, "bleed")) {
        status->bleed_stacks += stacks;
    } else if (rg_status_type_is(type, "shield")) {
        if (amount > 0) {
            status->shield_value += amount;
        }
    } else if (rg_status_type_is(type, "vulnerable")) {
        status->vulnerable_turns += stacks;
    } else if (rg_status_type_is(type, "weak")) {
        status->weak_turns += stacks;
    }
    /* Unknown effect types are ignored (the original only warns). */
}

rg_status_absorb_t rg_status_absorb_damage(rg_status_t *status, rg_fx_t incoming_damage) {
    rg_status_absorb_t result;
    result.absorbed = 0;
    result.remaining_damage = incoming_damage;
    result.shield_broke = false;

    if (incoming_damage <= 0 || status->shield_value <= 0) {
        return result;
    }

    if (status->shield_value >= incoming_damage) {
        result.absorbed = incoming_damage;
        status->shield_value -= incoming_damage;
        result.remaining_damage = 0;
        if (status->shield_value == 0) {
            result.shield_broke = true;
        }
    } else {
        result.absorbed = status->shield_value;
        result.remaining_damage = incoming_damage - status->shield_value;
        status->shield_value = 0;
        result.shield_broke = true;
    }
    return result;
}

/* DoT mitigation: `max(1, raw * (1 - defense / (defense + divisor)))`, computed
 * as `raw * divisor / denom` (one rounding). When the denominator is not
 * positive the original applies the raw value. */
static rg_fx_t rg_status_mitigated_damage(rg_fx_t raw, rg_fx_t defense_stat,
                                          rg_fx_t defense_divisor) {
    rg_fx_t denom = defense_stat + defense_divisor;
    rg_fx_t damage = raw;
    if (denom > 0) {
        damage = rg_fx_mul_fx_div(raw, defense_divisor, denom);
    }
    rg_fx_t floor_one = rg_fx_from_int(1);
    return damage < floor_one ? floor_one : damage;
}

int rg_status_tick_turn_start(rg_status_t *status, rg_stats_t *stats, rg_fx_t defense_divisor,
                              rg_status_event_t out_events[RG_STATUS_MAX_EVENTS]) {
    int count = 0;

    /* 1. Shield expiration. */
    if (status->shield_value > 0) {
        rg_status_event_t *event = &out_events[count++];
        event->type = RG_STATUS_EVENT_SHIELD_EXPIRED;
        event->amount = status->shield_value;
        event->remaining_stacks = 0;
        status->shield_value = 0;
    }

    /* 2. Burn tick: mitigated magic damage, then halve the stacks (floor). */
    if (status->burn_stacks > 0) {
        rg_fx_t damage = rg_status_mitigated_damage(rg_fx_from_int(status->burn_stacks),
                                                    stats->magic_resistance, defense_divisor);
        stats->hp -= damage;
        status->burn_stacks = status->burn_stacks / 2;

        rg_status_event_t *event = &out_events[count++];
        event->type = RG_STATUS_EVENT_BURN_TICK;
        event->amount = damage;
        event->remaining_stacks = status->burn_stacks;
    }

    return count;
}

bool rg_status_trigger_on_attack(rg_status_t *status, rg_stats_t *stats, rg_fx_t defense_divisor,
                                 rg_status_event_t *out_event) {
    if (status->bleed_stacks <= 0) {
        return false;
    }

    rg_fx_t damage = rg_status_mitigated_damage(rg_fx_from_int(status->bleed_stacks), stats->armor,
                                                defense_divisor);
    stats->hp -= damage;
    status->bleed_stacks -= 1;
    if (status->bleed_stacks < 0) {
        status->bleed_stacks = 0;
    }

    out_event->type = RG_STATUS_EVENT_BLEED_TRIGGER;
    out_event->amount = damage;
    out_event->remaining_stacks = status->bleed_stacks;
    return true;
}

int rg_status_tick_turn_end(rg_status_t *status, rg_stats_t *stats,
                            rg_status_event_t out_events[RG_STATUS_MAX_EVENTS]) {
    int count = 0;

    /* 1. Poison tick: pure damage, then decrement one stack. */
    if (status->poison_stacks > 0) {
        rg_fx_t damage = rg_fx_from_int(status->poison_stacks);
        stats->hp -= damage;
        status->poison_stacks -= 1;
        if (status->poison_stacks < 0) {
            status->poison_stacks = 0;
        }

        rg_status_event_t *event = &out_events[count++];
        event->type = RG_STATUS_EVENT_POISON_TICK;
        event->amount = damage;
        event->remaining_stacks = status->poison_stacks;
    }

    /* 2. Vulnerable decay. */
    if (status->vulnerable_turns > 0) {
        status->vulnerable_turns -= 1;
        if (status->vulnerable_turns == 0) {
            rg_status_event_t *event = &out_events[count++];
            event->type = RG_STATUS_EVENT_VULNERABLE_EXPIRED;
            event->amount = 0;
            event->remaining_stacks = 0;
        }
    }

    /* 3. Weak decay. */
    if (status->weak_turns > 0) {
        status->weak_turns -= 1;
        if (status->weak_turns == 0) {
            rg_status_event_t *event = &out_events[count++];
            event->type = RG_STATUS_EVENT_WEAK_EXPIRED;
            event->amount = 0;
            event->remaining_stacks = 0;
        }
    }

    return count;
}
