#ifndef RG_STATUS_H
#define RG_STATUS_H

#include <stdbool.h>

#include "gameplay/rg_fixed.h"
#include "gameplay/rg_stats.h"

/*
 * Tracks and resolves status effects (DoTs, shield, buffs/debuffs) for a single
 * combatant. Mirrors the original `CombatStatus`, minus its presentation bits
 * (the `status_changed` signal and the UI effect descriptors).
 */

/* A combatant can produce at most 3 events per phase (poison + vulnerable +
 * weak at turn end; shield expiry + burn at turn start). */
#define RG_STATUS_MAX_EVENTS 4

typedef enum {
    RG_STATUS_EVENT_NONE = 0,
    RG_STATUS_EVENT_SHIELD_EXPIRED,
    RG_STATUS_EVENT_BURN_TICK,
    RG_STATUS_EVENT_BLEED_TRIGGER,
    RG_STATUS_EVENT_POISON_TICK,
    RG_STATUS_EVENT_VULNERABLE_EXPIRED,
    RG_STATUS_EVENT_WEAK_EXPIRED
} rg_status_event_type_t;

typedef struct {
    rg_status_event_type_t type;
    /* Damage dealt, or shield protection lost. */
    rg_fx_t amount;
    /* Remaining DoT stacks after the tick (0 for non-tick events). */
    int remaining_stacks;
} rg_status_event_t;

typedef struct {
    int burn_stacks;
    int poison_stacks;
    int bleed_stacks;
    rg_fx_t shield_value;
    int vulnerable_turns;
    int weak_turns;
} rg_status_t;

typedef struct {
    rg_fx_t absorbed;
    rg_fx_t remaining_damage;
    bool shield_broke;
} rg_status_absorb_t;

rg_status_t rg_status_make(void);
void rg_status_reset(rg_status_t *status);

bool rg_status_is_weak(const rg_status_t *status);
bool rg_status_is_vulnerable(const rg_status_t *status);
bool rg_status_has_shield(const rg_status_t *status);

/* Applies `amount` of `type` (case-insensitive: burn, poison, bleed, shield,
 * vulnerable, weak). Unknown types are ignored. Mirrors the original's
 * `max(1, int(amount))` stacking, including its behaviour for amounts < 1. */
void rg_status_apply_effect(rg_status_t *status, const char *type, rg_fx_t amount);

/* Consumes shield against incoming damage. */
rg_status_absorb_t rg_status_absorb_damage(rg_status_t *status, rg_fx_t incoming_damage);

/* Ticks at the start of this combatant's active turn: expires any leftover
 * shield and deals mitigated magic damage from burn. Returns the event count. */
int rg_status_tick_turn_start(rg_status_t *status, rg_stats_t *stats, rg_fx_t defense_divisor,
                              rg_status_event_t out_events[RG_STATUS_MAX_EVENTS]);

/* Reacts when this combatant attacks: if bleeding, takes mitigated physical
 * damage and consumes one stack. */
bool rg_status_trigger_on_attack(rg_status_t *status, rg_stats_t *stats, rg_fx_t defense_divisor,
                                 rg_status_event_t *out_event);

/* Ticks at the end of this combatant's active turn: pure poison damage and
 * duration decay. Returns the event count. */
int rg_status_tick_turn_end(rg_status_t *status, rg_stats_t *stats,
                            rg_status_event_t out_events[RG_STATUS_MAX_EVENTS]);

#endif /* RG_STATUS_H */
