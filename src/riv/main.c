/*
 * RAVENGROUNDS - RIV cartridge entry point.
 *
 * Loads the balance data, hands the frame loop to the application controller
 * (`rg_ui_app`) and writes the output card. All libriv use is confined to this
 * layer and `src/ui` (see docs/architecture.md and ADR-0007).
 */

#include <riv.h>

#include "core/rg_database.h"
#include "core/rg_version.h"
#include "riv/rg_app.h"
#include "ui/rg_ui.h"

#define RG_TARGET_FPS 60

static const char *RG_DATA_CONFIG = "assets/data/game_config.csv";
static const char *RG_DATA_CLASSES = "assets/data/classes.csv";
static const char *RG_DATA_SKILLS = "assets/data/skills.csv";

static rg_database_t s_database;

/*
 * Writes the canonical run result. See ADR-0004 for the schema contract. The
 * run/build sections arrive in Phase 5; for now the card records the build
 * phase and the active screen so a replay can be identified.
 */
static void rg_write_outcard(const rg_ui_app_t *app) {
    riv->outcard_len =
        riv_snprintf((char *)riv->outcard, RIV_SIZE_OUTCARD,
                     "JSON{\"game\":\"%s\",\"version\":\"%s\",\"phase\":4,\"frames\":%d,"
                     "\"screen\":%d}",
                     RG_GAME_NAME, rg_version_string(), (int)riv->frame, (int)app->screen);
}

int main(void) {
    rg_ui_app_t app;

    riv->width = RG_UI_SCREEN_WIDTH;
    riv->height = RG_UI_SCREEN_HEIGHT;
    riv->target_fps = RG_TARGET_FPS;

    /* Failure leaves an empty database; the menu and race select do not need it,
     * and start-run is the first consumer. */
    (void)rg_database_load_from_files(&s_database, RG_DATA_CONFIG, RG_DATA_CLASSES, RG_DATA_SKILLS);

    rg_ui_app_init(&app, &s_database, riv->frame);

    do {
        rg_ui_action_t action = rg_ui_app_decode_action();

        rg_ui_app_update(&app, action, riv->frame);
        rg_ui_app_draw(&app, riv->frame);
        rg_write_outcard(&app);
    } while (riv_present());

    return 0;
}
