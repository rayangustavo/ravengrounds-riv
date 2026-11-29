#ifndef RG_SKILL_H
#define RG_SKILL_H

#include <stdbool.h>

#include "core/rg_csv.h"

#define RG_SKILL_COLUMN_COUNT 17
#define RG_SKILL_MAX_EFFECTS 4
#define RG_SKILL_EMPTY_ID -1
#define RG_SKILL_UPGRADE_OFFSET 24
#define RG_MAX_SKILLS 64
#define RG_SKILL_NAME_MAX 32
#define RG_SKILL_DESC_MAX 128
#define RG_EFFECT_TYPE_MAX 16

typedef enum { RG_DAMAGE_PHYSICAL = 0, RG_DAMAGE_MAGIC = 1 } rg_damage_type_t;

typedef enum {
    RG_EFF_COND_NONE = 0,
    RG_EFF_COND_SLOT0,
    RG_EFF_COND_SLOT_LAST,
    RG_EFF_COND_IF_BURN,
    RG_EFF_COND_IF_BLEED,
    RG_EFF_COND_IF_POISON,
    RG_EFF_COND_IF_SHIELD,
    RG_EFF_COND_IF_WEAK,
    RG_EFF_COND_IF_VULN
} rg_effect_condition_t;

typedef struct {
    rg_effect_condition_t condition;
    bool target_self;
    char effect_type[RG_EFFECT_TYPE_MAX];
    double amount;
} rg_skill_effect_t;

typedef struct {
    int id;
    char display_name[RG_SKILL_NAME_MAX];
    double physical;
    double magic;
    double mp_cost;
    rg_damage_type_t damage_type;
    int rank;
    int tier;
    int level;
    int art16_x;
    int art16_y;
    int art_x;
    int art_y;
    int description_ids[3];
    char description[RG_SKILL_DESC_MAX];
    int pool_copies;
    rg_skill_effect_t effects[RG_SKILL_MAX_EFFECTS];
    int effect_count;
    char raw_effects[64];
    int class_id;
} rg_skill_def_t;

bool rg_skill_from_row(const rg_csv_row_t *row, rg_skill_def_t *out_skill);
int rg_skill_parse_effects(const char *raw, rg_skill_effect_t out_effects[RG_SKILL_MAX_EFFECTS]);
bool rg_skill_is_physical(const rg_skill_def_t *skill);
bool rg_skill_is_base_skill(const rg_skill_def_t *skill);
int rg_skill_upgraded_id(const rg_skill_def_t *skill);

#endif /* RG_SKILL_H */