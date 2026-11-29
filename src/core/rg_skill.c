#include "core/rg_skill.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static void str_to_lower(char *str) {
    for (; *str; str++) {
        *str = (char)tolower((unsigned char)*str);
    }
}

static void trim_whitespace(char *str) {
    if (!str)
        return;
    int len = (int)strlen(str);
    while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\t' || str[len - 1] == '\r')) {
        str[len - 1] = '\0';
        len--;
    }
    char *start = str;
    while (*start == ' ' || *start == '\t' || *start == '\r') {
        start++;
    }
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }
}

static bool rg_parse_effect_condition(const char *tok, rg_effect_condition_t *out_cond) {
    if (strcmp(tok, "slot0") == 0) {
        *out_cond = RG_EFF_COND_SLOT0;
        return true;
    }
    if (strcmp(tok, "slot_last") == 0) {
        *out_cond = RG_EFF_COND_SLOT_LAST;
        return true;
    }
    if (strcmp(tok, "if_burn") == 0) {
        *out_cond = RG_EFF_COND_IF_BURN;
        return true;
    }
    if (strcmp(tok, "if_bleed") == 0) {
        *out_cond = RG_EFF_COND_IF_BLEED;
        return true;
    }
    if (strcmp(tok, "if_poison") == 0) {
        *out_cond = RG_EFF_COND_IF_POISON;
        return true;
    }
    if (strcmp(tok, "if_shield") == 0) {
        *out_cond = RG_EFF_COND_IF_SHIELD;
        return true;
    }
    if (strcmp(tok, "if_weak") == 0) {
        *out_cond = RG_EFF_COND_IF_WEAK;
        return true;
    }
    if (strcmp(tok, "if_vuln") == 0) {
        *out_cond = RG_EFF_COND_IF_VULN;
        return true;
    }
    return false;
}

int rg_skill_parse_effects(const char *raw, rg_skill_effect_t out_effects[RG_SKILL_MAX_EFFECTS]) {
    if (!raw || !out_effects || *raw == '\0') {
        return 0;
    }

    char buf[128];
    strncpy(buf, raw, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    trim_whitespace(buf);
    if (buf[0] == '\0') {
        return 0;
    }

    int count = 0;
    char *part = buf;

    while (part && *part && count < RG_SKILL_MAX_EFFECTS) {
        char *semi = strchr(part, ';');
        if (semi) {
            *semi = '\0';
        }

        trim_whitespace(part);
        if (*part != '\0') {
            char *tokens[4];
            int tok_count = 0;
            char *cursor = part;
            while (cursor != NULL && tok_count < 4) {
                tokens[tok_count++] = cursor;
                char *colon = strchr(cursor, ':');
                if (colon != NULL) {
                    *colon = '\0';
                    cursor = colon + 1;
                } else {
                    cursor = NULL;
                }
            }

            if (tok_count == 3 || tok_count == 4) {
                for (int i = 0; i < tok_count; i++) {
                    trim_whitespace(tokens[i]);
                    str_to_lower(tokens[i]);
                }

                rg_effect_condition_t cond = RG_EFF_COND_NONE;
                bool valid = true;
                int base = 0;
                if (tok_count == 4) {
                    valid = rg_parse_effect_condition(tokens[0], &cond);
                    base = 1;
                }

                if (valid) {
                    const char *target = tokens[base];
                    const char *type = tokens[base + 1];
                    const char *amount = tokens[base + 2];

                    rg_skill_effect_t *eff = &out_effects[count];
                    eff->condition = cond;
                    eff->target_self = (strcmp(target, "self") == 0);
                    strncpy(eff->effect_type, type, sizeof(eff->effect_type) - 1);
                    eff->effect_type[sizeof(eff->effect_type) - 1] = '\0';
                    eff->amount = strtod(amount, NULL);
                    count++;
                }
            }
        }

        if (semi) {
            part = semi + 1;
        } else {
            break;
        }
    }

    return count;
}

bool rg_skill_from_row(const rg_csv_row_t *row, rg_skill_def_t *out_skill) {
    if (!row || !out_skill || row->col_count < RG_SKILL_COLUMN_COUNT) {
        return false;
    }

    memset(out_skill, 0, sizeof(*out_skill));

    out_skill->id = (int)strtol(row->cells[0], NULL, 10);

    strncpy(out_skill->display_name, row->cells[1], sizeof(out_skill->display_name) - 1);
    out_skill->display_name[sizeof(out_skill->display_name) - 1] = '\0';

    out_skill->physical = strtod(row->cells[2], NULL);
    out_skill->magic = strtod(row->cells[3], NULL);
    out_skill->mp_cost = strtod(row->cells[4], NULL);
    out_skill->damage_type = (rg_damage_type_t)strtol(row->cells[5], NULL, 10);
    out_skill->rank = (int)strtol(row->cells[6], NULL, 10);
    out_skill->tier = (out_skill->rank > 1) ? out_skill->rank : 1;
    out_skill->level = (int)strtol(row->cells[7], NULL, 10);

    out_skill->art16_x = (int)strtol(row->cells[8], NULL, 10);
    out_skill->art16_y = (int)strtol(row->cells[9], NULL, 10);
    out_skill->art_x = (int)strtol(row->cells[10], NULL, 10);
    out_skill->art_y = (int)strtol(row->cells[11], NULL, 10);

    out_skill->description_ids[0] = (int)strtol(row->cells[12], NULL, 10);
    out_skill->description_ids[1] = (int)strtol(row->cells[13], NULL, 10);
    out_skill->description_ids[2] = (int)strtol(row->cells[14], NULL, 10);

    strncpy(out_skill->description, row->cells[15], sizeof(out_skill->description) - 1);
    out_skill->description[sizeof(out_skill->description) - 1] = '\0';

    out_skill->pool_copies = (int)strtol(row->cells[16], NULL, 10);

    out_skill->class_id = -1;
    if (row->col_count > 17 && row->cells[17] && row->cells[17][0] != '\0') {
        strncpy(out_skill->raw_effects, row->cells[17], sizeof(out_skill->raw_effects) - 1);
        out_skill->raw_effects[sizeof(out_skill->raw_effects) - 1] = '\0';
        out_skill->effect_count = rg_skill_parse_effects(row->cells[17], out_skill->effects);
    }

    if (row->col_count > 18 && row->cells[18] && row->cells[18][0] != '\0') {
        out_skill->class_id = (int)strtol(row->cells[18], NULL, 10);
    }

    return true;
}

bool rg_skill_is_physical(const rg_skill_def_t *skill) {
    if (!skill)
        return false;
    return skill->damage_type == RG_DAMAGE_PHYSICAL;
}

bool rg_skill_is_base_skill(const rg_skill_def_t *skill) {
    if (!skill)
        return false;
    return skill->level == 1;
}

int rg_skill_upgraded_id(const rg_skill_def_t *skill) {
    if (!skill)
        return -1;
    return skill->id + RG_SKILL_UPGRADE_OFFSET;
}