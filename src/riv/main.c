/*
 * RAVENGROUNDS - RIV cartridge entry point.
 *
 * Loads the balance data, hands the frame loop to the application controller
 * (`rg_ui_app`) and writes the output card. All libriv use is confined to this
 * layer and `src/ui` (see docs/architecture.md and ADR-0007).
 */

#include <riv.h>

#include "core/rg_database.h"
#include "core/rg_run_seed.h"
#include "riv/rg_app.h"
#include "ui/rg_ui.h"

#define RG_TARGET_FPS 60

/*
 * Balance data, by basename. The cartridge root is flat: `riv-mksqfs` strips the
 * host directories while packing (see the Makefile), so these files live at the
 * cartridge root even though the repository keeps them under `assets/data/`.
 * The cartridge process runs with the cartridge as its working directory.
 */
static const char *RG_DATA_CONFIG = "game_config.csv";
static const char *RG_DATA_CLASSES = "classes.csv";
static const char *RG_DATA_SKILLS = "skills.csv";

static rg_database_t s_database;

/* Writes the canonical run result. See ADR-0004 for the schema contract. */
static void rg_write_outcard(const rg_ui_app_t *app) {
    riv->outcard_len =
        (uint32_t)rg_ui_app_format_outcard(app, riv->frame, (char *)riv->outcard, RIV_SIZE_OUTCARD);
}

int main(void) {
    rg_ui_app_t app;
    uint64_t seed;

    riv->width = RG_UI_SCREEN_WIDTH;
    riv->height = RG_UI_SCREEN_HEIGHT;
    riv->target_fps = RG_TARGET_FPS;

    /* Declare the keys the game reads: libriv only tracks the gamepad codes by
     * default, and an untracked keyboard key never reaches `keys[]` (see
     * `rg_ui_app_track_keys`). */
    rg_ui_app_track_keys();

    /* Failure leaves an empty database; the menu and race select do not need it,
     * and start-run is the first consumer. */
    (void)rg_database_load_from_files(&s_database, RG_DATA_CONFIG, RG_DATA_CLASSES, RG_DATA_SKILLS);

    /* The run seed is the one input a replay cannot re-derive, so it arrives
     * from outside through the input card (see `rg_run_seed` for the accepted
     * forms). With no card it falls back to a fixed, reproducible default. */
    seed = rg_run_seed_parse((const char *)riv->incard, (size_t)riv->incard_len);

    rg_ui_app_init(&app, &s_database, riv->frame, seed);

    do {
        rg_ui_action_t action = rg_ui_app_decode_action();

        rg_ui_app_update(&app, action, riv->frame);
        rg_ui_app_draw(&app, riv->frame);
        rg_write_outcard(&app);
    } while (riv_present());

    return 0;
}
