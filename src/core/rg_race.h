#ifndef RG_RACE_H
#define RG_RACE_H

#define RG_RACE_COUNT 5

typedef struct {
    const char *id;
    const char *display_name;
    const char *title;
    const char *tagline;
    const char *lore;
    const char *traits_summary;
    int portrait_index;
} rg_race_def_t;

int rg_race_count(void);
const rg_race_def_t *rg_race_get_all(void);
const rg_race_def_t *rg_race_get_by_id(const char *id);
const rg_race_def_t *rg_race_get_by_index(int idx);
int rg_race_get_index(const char *id);

#endif /* RG_RACE_H */