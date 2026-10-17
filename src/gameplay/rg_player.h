#ifndef RG_PLAYER_H
#define RG_PLAYER_H

#include <stdbool.h>

#include "core/rg_class.h"
#include "core/rg_config.h"
#include "core/rg_database.h"
#include "gameplay/rg_armor.h"
#include "gameplay/rg_rng.h"
#include "gameplay/rg_stats.h"

/*
 * The player character entity: stats, equipment, bag and equipped skills.
 * Mirrors the original `PlayerCharacter`.
 *
 * Equipment and bag slots are owned by value (the original owns `Armor`
 * instances); build slots are pointers into the immutable database, where a
 * NULL pointer is an empty slot. The database must outlive the player.
 */

#define RG_PLAYER_BUILD_SLOTS 5
#define RG_PLAYER_EQUIPMENT_SLOTS RG_ARMOR_SLOT_COUNT
#define RG_PLAYER_BAG_SLOTS 12
#define RG_PLAYER_NAME_MAX 64
#define RG_PLAYER_RACE_ID_MAX 16

typedef struct {
    int level;
    int class_id;
    char character_class_name[RG_PLAYER_NAME_MAX];
    char race_id[RG_PLAYER_RACE_ID_MAX];
    char race_name[RG_PLAYER_NAME_MAX];
    int art_x;
    int art_y;
    int initial_skill_id;
    rg_stats_t stats;
    rg_armor_opt_t equipment[RG_PLAYER_EQUIPMENT_SLOTS];
    rg_armor_opt_t bag[RG_PLAYER_BAG_SLOTS];
    const rg_skill_def_t *build[RG_PLAYER_BUILD_SLOTS];
    int active_classes[RG_MAX_CLASSES];
    int active_class_count;
} rg_player_t;

/* Initialises an empty level-1 player (mirrors `_init`). */
void rg_player_init(rg_player_t *player);

/* Builds a Novice: baseline stats plus a rolled starting weapon. */
void rg_player_create_novice(rg_player_t *player, const rg_database_t *database, rg_rng_t *rng,
                             const char *race_id);
void rg_player_create(rg_player_t *player, const rg_class_def_t *class_definition,
                      const rg_database_t *database, rg_rng_t *rng);

/* Applies a drafted class: adds stat bonuses, registers affinity and updates
 * the visual identity. Duplicate classes are ignored. */
void rg_player_apply_class(rg_player_t *player, const rg_class_def_t *class_definition);

/* True when the player has affinity with `class_id` (+20% skill efficacy). */
bool rg_player_has_class_affinity(const rg_player_t *player, int class_id);

/* Equips `item` in its slot, returning the previously equipped piece (or an
 * empty slot). Bonuses are applied to `stats`. */
rg_armor_opt_t rg_player_equip(rg_player_t *player, const rg_armor_t *item);

/* Unequips `slot`, returning the removed piece (or an empty slot). */
rg_armor_opt_t rg_player_unequip(rg_player_t *player, rg_armor_slot_t slot);

/* Adds `item` to the first empty bag slot; returns the index or -1 when full. */
int rg_player_add_to_bag(rg_player_t *player, const rg_armor_t *item);

/* Removes the bag item at `slot_index`; returns it (or an empty slot). */
rg_armor_opt_t rg_player_remove_from_bag(rg_player_t *player, int slot_index);

/* The bag item at `slot_index`, or NULL when empty/out of range. */
const rg_armor_t *rg_player_get_bag_slot(const rg_player_t *player, int slot_index);
void rg_player_set_bag_slot(rg_player_t *player, int slot_index, const rg_armor_t *item);

/* Equips the bag item at `bag_slot_index`, replacing what was equipped there
 * back into the bag slot. Returns false when the bag slot is empty/invalid. */
bool rg_player_equip_from_bag(rg_player_t *player, int bag_slot_index);

/* Unequips `slot` into the first empty bag slot. Returns false when the slot is
 * empty or the bag is full. */
bool rg_player_unequip_to_bag(rg_player_t *player, rg_armor_slot_t slot);

/* Equips `item` directly into `target_slot` (weapons may go into either weapon
 * slot). Returns the replaced piece, or an empty slot when incompatible. */
rg_armor_opt_t rg_player_equip_to_slot(rg_player_t *player, const rg_armor_t *item,
                                       rg_armor_slot_t target_slot);

/* Swaps the two weapon slots. Only weapon pairs are supported. */
bool rg_player_swap_equip_slots(rg_player_t *player, rg_armor_slot_t slot_a,
                                rg_armor_slot_t slot_b);

/* Swaps two bag slots. */
bool rg_player_swap_bag_slots(rg_player_t *player, int a, int b);

/* Swaps or moves an item between an equipment slot and a bag slot. */
bool rg_player_swap_equip_with_bag(rg_player_t *player, rg_armor_slot_t equip_slot,
                                   int bag_slot_index);

/* The build skill at `slot_index`, or NULL when empty/out of range. */
const rg_skill_def_t *rg_player_get_skill(const rg_player_t *player, int slot_index);
void rg_player_set_skill(rg_player_t *player, int slot_index, const rg_skill_def_t *skill);

/* Level 1-2: 3 slots. Level 3-4: 4 slots. Level 5+: 5 slots. */
int rg_player_unlocked_build_slots(const rg_player_t *player);
bool rg_player_is_slot_unlocked(const rg_player_t *player, int slot_index);
int rg_player_first_empty_build_slot(const rg_player_t *player);
bool rg_player_is_build_full(const rg_player_t *player);

/* Applies level-up according to game configuration (preserves the original's
 * equipment double-counting quirk). */
void rg_player_level_up(rg_player_t *player, const rg_game_config_t *config);

#endif /* RG_PLAYER_H */
