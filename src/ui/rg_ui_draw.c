#include "ui/rg_ui_draw.h"

#include <riv.h>

#include <stdio.h>
#include <string.h>

#include "core/rg_version.h"
#include "gameplay/rg_damage.h"
#include "gameplay/rg_traits.h"
#include "ui/rg_ui.h"
#include "ui/rg_ui_fx.h"
#include "ui/rg_ui_text.h"

/*
 * Renderer only: no game logic belongs here (ADR-0007). It maps the kernel's
 * semantic colour roles to the RAVENGROUNDS palette and lays the screens out
 * at the fixed 240x136 reference resolution.
 *
 * Palette indices for the RAVENGROUNDS custom palette — single source of
 * truth is tools/rg_palette.py (generated into assets/art/palette.png and
 * loaded by riv_load_palette in src/riv/main.c, which replaces the libriv
 * defaults at indices 2..31 before any image loads).
 */
#define RG_UI_PAL_KEY 0        /* #000000 sprite colour key (alpha=0)   */
#define RG_UI_PAL_FONT 1       /* #FFFFFF font channel: riv_draw_text's */
                               /* swap palette remaps index 1 to `col`  */
#define RG_UI_PAL_SHADOW 2     /* shadow1 #14101c near black            */
#define RG_UI_PAL_PANEL 3      /* shadow2 #1c1626 plum black            */
#define RG_UI_PAL_BG 4         /* shadow3 #241d31 deep violet           */
#define RG_UI_PAL_BORDER 7     /* stone2  #4d4956 stone                 */
#define RG_UI_PAL_TRIM 16      /* ember2  #8a5a20 dark gold panel trim  */
#define RG_UI_PAL_TEXT_DIM 11  /* bone1   #b7ac97 faded bone            */
#define RG_UI_PAL_TEXT 13      /* bone3   #e4dac2 bone                  */
#define RG_UI_PAL_GOLD 18      /* ember4  #e6b450 old gold              */
#define RG_UI_PAL_HIGHLIGHT 19 /* ember5  #ffd98a torch flame           */
#define RG_UI_PAL_HP 22        /* blood3  #a01f2b crimson               */
#define RG_UI_PAL_DANGER 23    /* blood4  #d43a3a bright blood          */
#define RG_UI_PAL_MP 30        /* arcane3 #5a78c0 arcane blue           */

/*
 * Canonical colour per stat: HP lime green, MP mana blue, ATK amber orange,
 * MAG arcane violet, DEF warm gold, RES coral rose, SPD sky cyan, CRIT crimson.
 *
 * The cartridge draws from the fixed 30-colour dark-fantasy ramp
 * (tools/rg_palette.py) rather than free RGB, so each reference hue snaps to
 * its nearest ramp colour. Two land on the same index: MP and SPD target
 * near-identical azures (#3898ec / #2890dc) and the ramp holds no second
 * readable blue. RES takes the coral one step above CRIT's crimson instead of
 * a lighter rose, which is too pale for a 4x6 glyph. These are *text* colours
 * only — they style stat labels and never the gauges: the HP/MP bars keep the
 * battle HUD's crimson/blue.
 */
#define RG_UI_PAL_STAT_HP 27   /* moss3   #7fae3a <- HP   #47f641       */
#define RG_UI_PAL_STAT_MP 30   /* arcane3 #5a78c0 <- MP   #3898ec       */
#define RG_UI_PAL_STAT_ATK 17  /* ember3  #c08a2e <- ATK  #ef6e10       */
#define RG_UI_PAL_STAT_MAG 31  /* arcane4 #8a5ad0 <- MAG  #bf55ec       */
#define RG_UI_PAL_STAT_DEF 18  /* ember4  #e6b450 <- DEF  #e0b329       */
#define RG_UI_PAL_STAT_RES 24  /* blood5  #ff6b5a <- RES  #f78d8d       */
#define RG_UI_PAL_STAT_SPD 30  /* arcane3 #5a78c0 <- SPD  #2890dc       */
#define RG_UI_PAL_STAT_CRIT 23 /* blood4  #d43a3a <- CRIT #e74c3c       */

/* The one skill-effect colour that is not a stat colour: Weak is painted
 * in a neutral grey (#95a5a6). */
#define RG_UI_PAL_WEAK 9 /* stone5 #9a94a6 <- weak #95a5a6 */

static uint32_t rg_ui_color(rg_ui_color_t role) {
    switch (role) {
    case RG_UI_COLOR_BG:
        return RG_UI_PAL_BG;
    case RG_UI_COLOR_PANEL:
        return RG_UI_PAL_PANEL;
    case RG_UI_COLOR_BORDER:
        return RG_UI_PAL_BORDER;
    case RG_UI_COLOR_TEXT:
        return RG_UI_PAL_TEXT;
    case RG_UI_COLOR_TEXT_DIM:
        return RG_UI_PAL_TEXT_DIM;
    case RG_UI_COLOR_HIGHLIGHT:
        return RG_UI_PAL_HIGHLIGHT;
    case RG_UI_COLOR_GOLD:
        return RG_UI_PAL_GOLD;
    case RG_UI_COLOR_HP:
        return RG_UI_PAL_HP;
    case RG_UI_COLOR_MP:
        return RG_UI_PAL_MP;
    case RG_UI_COLOR_DANGER:
        return RG_UI_PAL_DANGER;
    default:
        return RG_UI_PAL_FONT;
    }
}

/*
 * The chrome kit (F4.3) is defined further down, next to the sheet loaders it
 * needs, but the race-select screen — which comes first — already frames its
 * detail card and draws a cursor. Declared here so that screen can use them.
 */
static void rg_ui_draw_panel_frame(int x, int y, int w, int h, uint32_t border);
static void rg_ui_draw_frame9_trim2(int x, int y, int w, int h);
static void rg_ui_draw_marker(int x, int y);
static void rg_ui_draw_marker_small(int x, int y);
static void rg_ui_draw_rule(int cx, int y, int half_w);

/*
 * Text uses the cartridge's own bitmap fonts rather than libriv's built-ins
 * (F4.1, ADR-0008). tools/make_font.py builds them from the two typeface
 * sources in tools/fonts, as single-colour PNGs whose *cell index is the ASCII
 * byte* — libriv's own convention — so riv_draw_text renders them with no
 * special casing. Call sites ask for a *role* and never a sheet id, so the
 * typeface is swapped here in one place.
 *
 * The cell is one pixel wider and taller than the glyph, and the cell width
 * *is* the advance: the wrapper below draws with `riv_draw_text_ex` and an
 * explicit `spacing = 0` (plain `riv_draw_text` would pass `spacing = size`).
 * A 4x6 glyph in a 5x7 cell therefore advances 5 px, so 240 px fits 48 columns
 * of body text and 34 of titles.
 */
typedef enum {
    RG_UI_FONT_BODY, /* font4x6.png — HUD, lists, body copy */
    RG_UI_FONT_HEAD, /* font6x8.png — screen titles, names  */
    RG_UI_FONT_COUNT
} rg_ui_font_role_t;

/*
 * The authored sheets already carry the inter-glyph breathing room inside the
 * cell (a 4x6 glyph in a 5x7 cell, a 6x8 glyph in a 7x9 cell), so the cell
 * width is the advance: the text is drawn with `riv_draw_text_ex` and **zero**
 * extra spacing. Plain `riv_draw_text` would pass `spacing = size`, adding a
 * second pixel of gap and silently widening every string by 1px per character.
 */
#define RG_UI_FONT_BODY_CELL_W 5 /* 4x6 glyph + gap; 240 / 5 = 48 columns */
#define RG_UI_FONT_BODY_CELL_H 7
#define RG_UI_FONT_HEAD_CELL_W 7 /* 6x8 glyph + gap; 240 / 7 = 34 columns */
#define RG_UI_FONT_HEAD_CELL_H 9

typedef struct {
    uint64_t sheet; /* libriv spritesheet id, resolved once */
    int advance;    /* px per character, matching `sheet`   */
    int spacing;    /* extra px libriv adds between glyphs  */
} rg_ui_font_t;

/*
 * Loads a font sheet on first use. A missing PNG falls back to libriv's
 * built-in sheet so the frame still draws (AGENTS.md gotcha); the built-in
 * metrics are narrower, so the fallback is a safety net for a broken image
 * rather than a supported layout.
 */
static const rg_ui_font_t *rg_ui_font(rg_ui_font_role_t role) {
    static rg_ui_font_t fonts[RG_UI_FONT_COUNT];
    static bool tried[RG_UI_FONT_COUNT];

    if ((int)role < 0 || (int)role >= RG_UI_FONT_COUNT) {
        role = RG_UI_FONT_BODY;
    }
    if (!tried[role]) {
        static const char *const files[RG_UI_FONT_COUNT] = {"font4x6.png", "font6x8.png"};
        static const uint32_t cell_w[RG_UI_FONT_COUNT] = {RG_UI_FONT_BODY_CELL_W,
                                                          RG_UI_FONT_HEAD_CELL_W};
        static const uint32_t cell_h[RG_UI_FONT_COUNT] = {RG_UI_FONT_BODY_CELL_H,
                                                          RG_UI_FONT_HEAD_CELL_H};
        static const uint64_t built_in[RG_UI_FONT_COUNT] = {RIV_SPRITESHEET_FONT_3X5,
                                                            RIV_SPRITESHEET_FONT_5X7};
        static const int built_in_advance[RG_UI_FONT_COUNT] = {4, 6};
        uint64_t image = riv_make_image(files[role], RG_UI_PAL_KEY);

        tried[role] = true;
        fonts[role].sheet =
            image != 0 ? riv_make_spritesheet(image, cell_w[role], cell_h[role]) : 0;
        if (fonts[role].sheet != 0) {
            fonts[role].advance = (int)cell_w[role];
            fonts[role].spacing = 0; /* the 1px gap is inside the cell */
        } else {
            fonts[role].sheet = built_in[role];
            fonts[role].advance = built_in_advance[role];
            fonts[role].spacing = 1; /* libriv's own legibility spacing */
        }
    }
    return &fonts[role];
}

/* Advance of one character of `role` in px, for column and width arithmetic. */
static int rg_ui_font_advance(rg_ui_font_role_t role) { return rg_ui_font(role)->advance; }

/* Flat fallback fill; every screen starts on its painted backdrop instead. */
void rg_ui_draw_clear(void) { riv_clear(rg_ui_color(RG_UI_COLOR_BG)); }

/*
 * Every UI string is drawn with a dark drop shadow. Over the painted backdrops
 * that is what keeps headline text legible; inside the opaque panels the shadow
 * colour (#14101c) is a near-match for the panel fill (#1c1626), so it just
 * reads as the same surface. The offset scales with the glyph size, and the
 * font channel (palette index 1) is remapped by libriv per draw, so the shadow
 * needs no extra art.
 *
 * `riv_draw_text` is aliased to this wrapper right below, which shadows every
 * call site in the file without touching any of them. The wrapper body itself
 * is compiled before the alias exists, so it calls the real libriv function.
 */
static void rg_ui_text_shadowed(const char *text, rg_ui_font_role_t role, riv_align anchor,
                                int64_t x, int64_t y, int64_t size, int64_t color) {
    const rg_ui_font_t *font = rg_ui_font(role);
    int64_t offset = size > 1 ? 2 : 1;
    int64_t spacing = (int64_t)font->spacing * size;

    riv_draw_text_ex(text, font->sheet, anchor, x + offset, y + offset, size, size, spacing,
                     spacing, RG_UI_PAL_SHADOW);
    riv_draw_text_ex(text, font->sheet, anchor, x, y, size, size, spacing, spacing, color);
}

/*
 * Shadowless draw for dense rows inside opaque dark panels, where a 1px drop
 * shadow would eat into the vertical gap between lines.
 */
static void rg_ui_draw_text_plain(const char *text, rg_ui_font_role_t role, riv_align anchor,
                                  int64_t x, int64_t y, int64_t size, int64_t color) {
    const rg_ui_font_t *font = rg_ui_font(role);
    int64_t spacing = (int64_t)font->spacing * size;

    riv_draw_text_ex(text, font->sheet, anchor, x, y, size, size, spacing, spacing, color);
}
#define riv_draw_text(text, font, anchor, x, y, size, color)                                       \
    rg_ui_text_shadowed((text), (font), (anchor), (x), (y), (size), (color))

typedef enum {
    RG_UI_STAT_HP = 0,
    RG_UI_STAT_MP,
    RG_UI_STAT_ATK,
    RG_UI_STAT_MAG,
    RG_UI_STAT_DEF,
    RG_UI_STAT_RES,
    RG_UI_STAT_SPD,
    RG_UI_STAT_CRIT,
    RG_UI_STAT_COUNT
} rg_ui_stat_t;

typedef struct {
    const char *label;
    uint32_t color; /* palette index the label and the value draw in */
} rg_ui_stat_style_t;

/* Stat display order, with the percentile stat last. */
static const rg_ui_stat_style_t RG_UI_STAT_STYLE[RG_UI_STAT_COUNT] = {
    {"HP", RG_UI_PAL_STAT_HP},   {"MP", RG_UI_PAL_STAT_MP},     {"ATK", RG_UI_PAL_STAT_ATK},
    {"MAG", RG_UI_PAL_STAT_MAG}, {"DEF", RG_UI_PAL_STAT_DEF},   {"RES", RG_UI_PAL_STAT_RES},
    {"SPD", RG_UI_PAL_STAT_SPD}, {"CRIT", RG_UI_PAL_STAT_CRIT},
};

static uint32_t rg_ui_stat_color(rg_ui_stat_t stat) {
    return (unsigned)stat < RG_UI_STAT_COUNT ? RG_UI_STAT_STYLE[stat].color : RG_UI_PAL_FONT;
}

static const char *rg_ui_stat_label(rg_ui_stat_t stat) {
    return (unsigned)stat < RG_UI_STAT_COUNT ? RG_UI_STAT_STYLE[stat].label : "?";
}

/*
 * The number the character sheet shows for a stat. HP/MP read their maxima:
 * every battle is prepared with `rg_stats_restore_hp_and_mp`, so the maximum
 * is what the next round actually starts from. Speed reads the value turn
 * order compares, which level-up raises ahead of `total_speed`.
 */
static rg_fx_t rg_ui_stat_value(const rg_player_t *player, rg_ui_stat_t stat) {
    const rg_stats_t *s = &player->stats;

    switch (stat) {
    case RG_UI_STAT_HP:
        return s->total_hp;
    case RG_UI_STAT_MP:
        return s->total_mp;
    case RG_UI_STAT_ATK:
        return s->total_physical_power;
    case RG_UI_STAT_MAG:
        return s->total_magic_power;
    case RG_UI_STAT_DEF:
        return s->total_armor;
    case RG_UI_STAT_RES:
        return s->total_magic_resistance;
    case RG_UI_STAT_SPD:
        return s->speed;
    case RG_UI_STAT_CRIT:
        return s->critical_chance;
    default:
        return 0;
    }
}

/* The stat's whole number, with the percentile sufficed: "500" or "2%". */
static void rg_ui_stat_text(char *buf, int size, rg_fx_t value, rg_ui_stat_t stat) {
    int len = rg_ui_text_fx(buf, size, value, 0);

    if (stat == RG_UI_STAT_CRIT && len + 1 < size) {
        buf[len] = '%';
        buf[len + 1] = '\0';
    }
}

/* An armour piece's roll for one stat, in the same order as the sheet. */
static rg_fx_t rg_ui_armor_stat(const rg_armor_t *item, rg_ui_stat_t stat) {
    switch (stat) {
    case RG_UI_STAT_HP:
        return item->total_hp;
    case RG_UI_STAT_MP:
        return item->total_mp;
    case RG_UI_STAT_ATK:
        return item->total_physical_power;
    case RG_UI_STAT_MAG:
        return item->total_magic_power;
    case RG_UI_STAT_DEF:
        return item->total_armor;
    case RG_UI_STAT_RES:
        return item->total_magic_resistance;
    case RG_UI_STAT_SPD:
        return item->total_speed;
    case RG_UI_STAT_CRIT:
        return item->critical_chance;
    default:
        return 0;
    }
}

/* One "+5 ATK" bonus line, in the stat's canonical colour. */
static void rg_ui_draw_stat_line(int x, int y, rg_ui_stat_t stat, rg_fx_t value) {
    char buf[16];
    const char *label = rg_ui_stat_label(stat);

    rg_ui_stat_text(buf, (int)sizeof(buf), value, stat);
    riv_draw_text(riv_tprintf("+%s %s", buf, label), RG_UI_FONT_BODY, RIV_TOPLEFT, x, y, 1,
                  rg_ui_stat_color(stat));
}

/*
 * Painted backdrops. Each screen owns a full-screen 240x136 scene shipped as
 * `bg_<screen>.png` (see docs/art-manifest.md) and blitted under the UI. The
 * art is opaque and already quantised to the cartridge palette, so colour key
 * 0 is unused by it. Loaded lazily and cached; a missing file falls back to the
 * flat background colour instead of aborting the frame (AGENTS.md gotcha).
 */
static const char *const RG_UI_BACKDROP_FILES[RG_UI_SCREEN_COUNT] = {
    "bg_menu.png",  "bg_race.png", "bg_shop.png", "bg_battle.png",
    "bg_draft.png", "bg_over.png", "bg_menu.png",
};

static uint64_t rg_ui_backdrop_image(rg_ui_screen_t screen) {
    static uint64_t images[RG_UI_SCREEN_COUNT];
    static bool tried[RG_UI_SCREEN_COUNT];

    if ((int)screen < 0 || (int)screen >= RG_UI_SCREEN_COUNT) {
        return 0;
    }
    if (!tried[screen]) {
        tried[screen] = true;
        images[screen] = riv_make_image(RG_UI_BACKDROP_FILES[screen], RG_UI_PAL_KEY);
    }
    return images[screen];
}

/* Starts a screen: the painted backdrop, or the flat background colour. */
static void rg_ui_draw_backdrop(rg_ui_screen_t screen) {
    uint64_t image = rg_ui_backdrop_image(screen);

    if (image == 0) {
        rg_ui_draw_clear();
        return;
    }
    riv_draw_image_rect(image, 0, 0, RG_UI_SCREEN_WIDTH, RG_UI_SCREEN_HEIGHT, 0, 0, 1, 1);
}

/*
 * Ordered-dither overlays (tools/make_dither.py, docs/art-manifest.md). Index
 * 0 in the mask is the colour key, so the unlit pixels show the scene through
 * and one blit paints a half-tone haze of light over it — an impact without a
 * painted rectangle. Same lazy cache as the backdrops.
 */
#define RG_UI_DITHER_IMPACT 0 /* faint full-screen haze after a turn lands */
#define RG_UI_DITHER_HIT 1    /* dense hatch over a portrait that was struck */
#define RG_UI_DITHER_COUNT 2

static const char *const RG_UI_DITHER_FILES[RG_UI_DITHER_COUNT] = {
    "dither.png",
    "dither_hit.png",
};

static uint64_t rg_ui_dither_image(int which) {
    static uint64_t images[RG_UI_DITHER_COUNT];
    static bool tried[RG_UI_DITHER_COUNT];

    if (which < 0 || which >= RG_UI_DITHER_COUNT) {
        return 0;
    }
    if (!tried[which]) {
        tried[which] = true;
        images[which] = riv_make_image(RG_UI_DITHER_FILES[which], RG_UI_PAL_KEY);
    }
    return images[which];
}

/* Lays a dither mask over an arbitrary rectangle; a zero mask is a no-op. */
static void rg_ui_draw_dither(int which, int x, int y, int w, int h) {
    uint64_t image = rg_ui_dither_image(which);

    if (image == 0 || w <= 0 || h <= 0) {
        return;
    }
    riv_draw_image_rect(image, x, y, w, h, x, y, 1, 1);
}

/*
 * The transition curtain (ADR-0008). Over `RG_UI_TRANSITION_FRAMES` two solid
 * bands part from the centre of the display towards the top and bottom edges,
 * each carrying a 1px gold lip on its inner face. At frame `start` the screen
 * is fully covered; `RG_UI_TRANSITION_FRAMES` later it is fully revealed. It
 * uses the near-black palette entry rather than the colour key, so it reads as
 * ink closing over the scene instead of a hole in it, and it costs six
 * rectangle fills per frame for the eight frames it is up.
 */
void rg_ui_draw_transition(uint64_t start, uint64_t frame) {
    uint64_t elapsed = rg_fx_elapsed(start, frame);
    int band;

    if (elapsed >= RG_UI_TRANSITION_FRAMES) {
        return;
    }
    /* The curtain is fully shut on the frame the screen changes and opens
     * linearly; the +1 keeps frame `start` itself completely covered. */
    band = (int)((RG_UI_TRANSITION_FRAMES - elapsed) * (RG_UI_SCREEN_HEIGHT / 2) /
                 RG_UI_TRANSITION_FRAMES);
    if (band <= 0) {
        return;
    }
    riv_draw_rect_fill(0, 0, RG_UI_SCREEN_WIDTH, band, RG_UI_PAL_SHADOW);
    riv_draw_rect_fill(0, RG_UI_SCREEN_HEIGHT - band, RG_UI_SCREEN_WIDTH, band, RG_UI_PAL_SHADOW);
    /* Gold lip on the inner edge of each band. */
    riv_draw_rect_fill(0, band - 1, RG_UI_SCREEN_WIDTH, 1, RG_UI_PAL_GOLD);
    riv_draw_rect_fill(0, RG_UI_SCREEN_HEIGHT - band, RG_UI_SCREEN_WIDTH, 1, RG_UI_PAL_GOLD);
}

/*
 * Selection markers (ADR-0008). Every cursor on every screen is drawn through
 * these two helpers so the same life is applied everywhere: the marker blinks
 * on a slow duty cycle, and it "leans" a pixel in the direction the cursor
 * last moved before springing back. Both are pure functions of the frame
 * stamps the kernels carry.
 */
#define RG_UI_CURSOR_BLINK_HALF 12
#define RG_UI_CURSOR_LEAN_FRAMES 6

/* 1 while the marker should be visible this frame. */
static bool rg_ui_cursor_on(uint64_t frame) {
    return rg_fx_blink(frame, RG_UI_CURSOR_BLINK_HALF) != 0;
}

/* Horizontal offset for a marker that last moved in `dir`. */
static int rg_ui_cursor_lean(uint64_t move_frame, int dir, uint64_t frame) {
    if (dir == 0) {
        return 0;
    }
    return rg_fx_ease_out(move_frame, frame, RG_UI_CURSOR_LEAN_FRAMES, dir, 0);
}

/* Frames the menu title takes to breathe one pixel up and back. */
#define RG_UI_MENU_BREATH_HALF 45
#define RG_UI_LOGO_Y 36

void rg_ui_draw_menu(const rg_ui_menu_t *menu, uint64_t frame) {
    /* The title drifts a single pixel on a slow breath, so the still title
     * screen is never quite frozen. */
    int breath = rg_fx_breath(frame, 1, RG_UI_MENU_BREATH_HALF);
    static uint64_t s_logo_img;
    static bool s_logo_tried;

    rg_ui_draw_backdrop(RG_UI_SCREEN_MENU);

    if (!s_logo_tried) {
        s_logo_tried = true;
        s_logo_img = riv_make_image("logo_ravengrounds.png", RG_UI_PAL_KEY);
    }
    if (s_logo_img != 0) {
        riv_draw_image_rect(s_logo_img, (RG_UI_SCREEN_WIDTH - 240) / 2, RG_UI_LOGO_Y + breath, 240,
                            28, 0, 2, 1, 1);
    } else {
        riv_draw_text("RAVENGROUNDS", RG_UI_FONT_HEAD, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                      36 + breath, 3, rg_ui_color(RG_UI_COLOR_GOLD));
    }

    riv_draw_text("riv edition", RG_UI_FONT_BODY, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 66, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));

    if (rg_ui_menu_prompt_on(menu, frame)) {
        riv_draw_text("PRESS ANY KEY", RG_UI_FONT_HEAD, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                      RG_UI_SCREEN_HEIGHT - 28, 1, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    }

    riv_draw_text(riv_tprintf("v%s", rg_version_string()), RG_UI_FONT_BODY, RIV_BOTTOMRIGHT,
                  RG_UI_SCREEN_WIDTH - 2, RG_UI_SCREEN_HEIGHT - 2, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}

/* Draws wrapped text into a box, returning the y after the last line. */
static int rg_ui_draw_wrapped(const char *text, int x, int y, int max_cols, int max_y,
                              uint32_t color) {
    char line[64];
    int offset = 0;

    while (y + 5 <= max_y &&
           rg_ui_text_next_line(text, &offset, max_cols, line, (int)sizeof(line)) > 0) {
        riv_draw_text(line, RG_UI_FONT_BODY, RIV_TOPLEFT, x, y, 1, color);
        y += 8;
    }
    return y;
}

/* Frames the race card takes to slide in after it is opened or the selection
 * moves. */
#define RG_UI_RACE_CARD_SLIDE_FRAMES 6

void rg_ui_draw_race_select(const rg_ui_race_select_t *state, uint64_t frame) {
    const rg_race_def_t *race;
    int count = rg_ui_race_select_count();
    int lean = rg_ui_cursor_lean(state->move_frame, state->move_dir, frame);
    int i;

    rg_ui_draw_backdrop(RG_UI_SCREEN_RACE_SELECT);

    riv_draw_text("CHOOSE YOUR RACE", RG_UI_FONT_HEAD, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 4, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    rg_ui_draw_rule(RG_UI_SCREEN_WIDTH / 2, 15, 58);

    /* Left list of races. */
    for (i = 0; i < count; i++) {
        const rg_race_def_t *entry = rg_race_get_by_index(i);
        bool selected = (i == state->selected_index);
        int y = 24 + i * 12;

        if (selected) {
            riv_draw_rect_fill(4, y - 2, 90, 11, rg_ui_color(RG_UI_COLOR_PANEL));
            riv_draw_rect_line(4, y - 2, 90, 11, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
            /* The marker leans into the direction it last travelled. */
            if (rg_ui_cursor_on(frame)) {
                rg_ui_draw_marker(7 + lean, y);
            }
        }
        riv_draw_text(entry->display_name, RG_UI_FONT_HEAD, RIV_TOPLEFT, 16, y, 1,
                      selected ? rg_ui_color(RG_UI_COLOR_HIGHLIGHT)
                               : rg_ui_color(RG_UI_COLOR_TEXT));
    }

    /* Detail / lore card. */
    {
        const int px = 100;
        const int py = 18;
        const int pw = 132;
        const int ph = 112;
        const int inner_x = px + 6;
        const int max_cols = (pw - 12) / rg_ui_font_advance(RG_UI_FONT_BODY);
        /* Opening the card (or swapping the race under it) slides the contents
         * in from the right, so the swap reads as a change of subject. */
        int slide = rg_fx_ease_out(state->open_frame, frame, RG_UI_RACE_CARD_SLIDE_FRAMES, 8, 0);
        uint32_t border =
            rg_ui_color(state->modal_open ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_BORDER);
        int y;

        rg_ui_draw_panel_frame(px, py, pw, ph, border);

        race = rg_ui_race_select_current(state);
        if (race) {
            riv_draw_text(race->display_name, RG_UI_FONT_HEAD, RIV_TOPLEFT, inner_x + slide, py + 6,
                          1, rg_ui_color(RG_UI_COLOR_GOLD));
            riv_draw_text(race->title, RG_UI_FONT_BODY, RIV_TOPLEFT, inner_x + slide, py + 18, 1,
                          rg_ui_color(RG_UI_COLOR_TEXT_DIM));

            y = py + 32;
            if (state->modal_open) {
                rg_ui_draw_wrapped(race->lore, inner_x + slide, y, max_cols, py + ph - 6,
                                   rg_ui_color(RG_UI_COLOR_TEXT));
            } else {
                riv_draw_text("TRAITS", RG_UI_FONT_BODY, RIV_TOPLEFT, inner_x + slide, y, 1,
                              rg_ui_color(RG_UI_COLOR_TEXT_DIM));
                rg_ui_draw_wrapped(race->traits_summary, inner_x + slide, y + 10, max_cols,
                                   py + ph - 6, rg_ui_color(RG_UI_COLOR_TEXT));
            }
        }
    }

    riv_draw_text(state->modal_open ? "ENTER: START   ESC: CLOSE" : "ENTER: INSPECT   ESC: BACK",
                  RG_UI_FONT_BODY, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, RG_UI_SCREEN_HEIGHT - 8, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}

/* ---- Shop ------------------------------------------------------------- */

/*
 * At 240x136 the two shop columns and a readable skill description cannot all
 * fit on one screen, so the shop is two pages sharing a header: the skill
 * market (offers, rotation, and a description band beside the hero's sheet)
 * and the gear sheet. The layout maths lives here, not in the kernel, so the
 * reference resolution stays a presentation concern (ADR-0007).
 */
#define RG_UI_SHOP_ROW_H 14
#define RG_UI_SHOP_HEADER_Y 1
/* Single-line footer shared across all shop tabs and the armor reward view. */
#define RG_UI_SHOP_KEY_Y 128 /* centered inside y=126..135 footer strip */

/*
 * Skill icons are 16x16 cells of one sheet (assets/art/skills16.png), laid out
 * 8 columns wide to mirror the `art16_x`/`art16_y` coordinates in skills.csv.
 * The sheet is loaded lazily on first use so a missing file degrades to the
 * text labels instead of aborting the frame.
 */
#define RG_UI_SKILL_ICON_SIZE 16
#define RG_UI_SKILL_SHEET_COLS 8
static uint64_t s_skill_sheet;   /* 0 = not loaded yet */
static bool s_skill_sheet_tried; /* only attempt the load once */

static uint64_t rg_ui_skill_sheet(void) {
    if (!s_skill_sheet_tried) {
        s_skill_sheet_tried = true;
        s_skill_sheet = riv_make_spritesheet(riv_make_image("skills16.png", RG_UI_PAL_KEY),
                                             RG_UI_SKILL_ICON_SIZE, RG_UI_SKILL_ICON_SIZE);
    }
    return s_skill_sheet;
}

/* Draws the 16x16 icon for `skill` at (x, y). No-op when the sheet is absent. */
static void rg_ui_draw_skill_icon(const rg_skill_def_t *skill, int x, int y) {
    uint64_t sheet = rg_ui_skill_sheet();
    uint32_t n;

    if (sheet == 0 || skill == NULL) {
        return;
    }
    /* art16_x/y are pixel offsets into the sheet; convert to a cell index. */
    n = (uint32_t)(skill->art16_x / RG_UI_SKILL_ICON_SIZE) +
        (uint32_t)(skill->art16_y / RG_UI_SKILL_ICON_SIZE) * RG_UI_SKILL_SHEET_COLS;
    riv_draw_sprite(n, sheet, x, y, 1, 1, 1, 1);
}

/*
 * The remaining sheets load lazily the same way, so a missing file degrades to
 * a text/plain fallback instead of aborting the frame (AGENTS.md gotcha).
 * status8.png (8x8 status icons), equipment16.png (16x16 gear icons),
 * characters32.png / enemies32.png (32x32 combatant portraits) and ui8.png
 * (8x8 UI frame tiles) all sit at the cartridge root. Cell indices follow
 * docs/art-manifest.md. Every PNG keeps alpha=0 background, and colour key 0
 * makes libriv store those pixels at index 0 (skipped when drawing): authored
 * art therefore never uses opaque pure black — tools/quantize.py enforces it.
 */
static uint64_t rg_ui_make_sheet(const char *filename, uint32_t cell) {
    return riv_make_spritesheet(riv_make_image(filename, RG_UI_PAL_KEY), cell, cell);
}

static uint64_t s_status_sheet;
static bool s_status_sheet_tried;
static uint64_t rg_ui_status_sheet(void) {
    if (!s_status_sheet_tried) {
        s_status_sheet_tried = true;
        s_status_sheet = rg_ui_make_sheet("status8.png", 8);
    }
    return s_status_sheet;
}

static uint64_t s_equip_sheet;
static bool s_equip_sheet_tried;
static uint64_t rg_ui_equip_sheet(void) {
    if (!s_equip_sheet_tried) {
        s_equip_sheet_tried = true;
        s_equip_sheet = rg_ui_make_sheet("equipment16.png", 16);
    }
    return s_equip_sheet;
}

static uint64_t s_char_sheet;
static bool s_char_sheet_tried;
static uint64_t rg_ui_char_sheet(void) {
    if (!s_char_sheet_tried) {
        s_char_sheet_tried = true;
        s_char_sheet = rg_ui_make_sheet("characters32.png", 32);
    }
    return s_char_sheet;
}

static uint64_t s_enemy_sheet;
static bool s_enemy_sheet_tried;
static uint64_t rg_ui_enemy_sheet(void) {
    if (!s_enemy_sheet_tried) {
        s_enemy_sheet_tried = true;
        s_enemy_sheet = rg_ui_make_sheet("enemies32.png", 32);
    }
    return s_enemy_sheet;
}

static uint64_t s_ui_sheet;
static bool s_ui_sheet_tried;
static uint64_t rg_ui_ui8_sheet(void) {
    if (!s_ui_sheet_tried) {
        s_ui_sheet_tried = true;
        s_ui_sheet = rg_ui_make_sheet("ui8.png", 8);
    }
    return s_ui_sheet;
}

/*
 * chrome8.png — dark-fantasy chrome for the small list panels the 8x8-trim
 * `ui8.png` frame cannot reach (its corner tiles are a full 8x8, so a panel
 * narrower than 16px gets no frame at all). Same 8x8 grid, 32 cells, loaded
 * lazily with the same missing-file fallback; the cell map lives in
 * docs/art-manifest.md. `rg_ui_draw_frame9_trim2` draws the 2px trim itself
 * with rectangle fills and layers these cells as ornaments on top.
 */
static uint64_t s_chrome_sheet;
static bool s_chrome_sheet_tried;
static uint64_t rg_ui_chrome_sheet(void) {
    if (!s_chrome_sheet_tried) {
        s_chrome_sheet_tried = true;
        s_chrome_sheet = rg_ui_make_sheet("chrome8.png", 8);
    }
    return s_chrome_sheet;
}

#define RG_UI_CHROME_TL 0
#define RG_UI_CHROME_TR 1
#define RG_UI_CHROME_BL 2
#define RG_UI_CHROME_BR 3
#define RG_UI_CHROME_TOP 4
#define RG_UI_CHROME_BOTTOM 5
#define RG_UI_CHROME_LEFT 6
#define RG_UI_CHROME_RIGHT 7
#define RG_UI_CHROME_DIAMOND 9
#define RG_UI_CHROME_RIVET 10
#define RG_UI_CHROME_CURSOR 11
#define RG_UI_CHROME_GEM 12
#define RG_UI_CHROME_TROPHY 20
#define RG_UI_CHROME_HEART 21
#define RG_UI_CHROME_SWORDS 22
#define RG_UI_CHROME_COIN 23

/* Draws an 8x8 icon from chrome8.png; returns false when the sheet is absent. */
static bool rg_ui_draw_chrome_icon(int cell, int x, int y) {
    uint64_t sheet = rg_ui_chrome_sheet();

    if (sheet == 0) {
        return false;
    }
    riv_draw_sprite((uint32_t)cell, sheet, x, y, 1, 1, 1, 1);
    return true;
}

/* One [icon][value] status chip; returns the x after it. Falls back to a short
 * text code when the icon sheet is missing. */
static int rg_ui_draw_status_chip(uint64_t sheet, int cell, int x, int y, const char *code,
                                  const char *value, uint32_t color) {
    int w;

    if (sheet != 0) {
        riv_draw_sprite((uint32_t)cell, sheet, x, y, 1, 1, 1, 1);
        w = 8;
        if (value != NULL && value[0] != '\0') {
            riv_draw_text(value, RG_UI_FONT_BODY, RIV_TOPLEFT, x + 9, y + 2, 1, color);
            w = 9 + (int)strlen(value) * rg_ui_font_advance(RG_UI_FONT_BODY);
        }
    } else {
        riv_draw_text(riv_tprintf("%s%s", code, value != NULL ? value : ""), RG_UI_FONT_BODY,
                      RIV_TOPLEFT, x, y + 2, 1, color);
        w = ((int)strlen(code) + (value != NULL ? (int)strlen(value) : 0)) *
            rg_ui_font_advance(RG_UI_FONT_BODY);
    }
    return x + w + 3;
}

/* Draws a combatant's active status effects as [8x8 icon][value] chips from
 * (x, y) left-to-right. Only active effects appear; a clean combatant draws
 * nothing. This is the battle screen's key legibility feature. */
static int rg_ui_draw_status_row(const rg_status_t *status, int x, int y) {
    uint64_t sheet = rg_ui_status_sheet();
    char vbuf[8];

    if (status == NULL) {
        return x;
    }
    if (status->poison_stacks > 0) {
        snprintf(vbuf, sizeof(vbuf), "%d", status->poison_stacks);
        x = rg_ui_draw_status_chip(sheet, 0, x, y, "PN", vbuf, rg_ui_color(RG_UI_COLOR_HP));
    }
    if (status->bleed_stacks > 0) {
        snprintf(vbuf, sizeof(vbuf), "%d", status->bleed_stacks);
        x = rg_ui_draw_status_chip(sheet, 1, x, y, "BL", vbuf, rg_ui_color(RG_UI_COLOR_DANGER));
    }
    if (status->burn_stacks > 0) {
        snprintf(vbuf, sizeof(vbuf), "%d", status->burn_stacks);
        x = rg_ui_draw_status_chip(sheet, 2, x, y, "BU", vbuf, rg_ui_color(RG_UI_COLOR_GOLD));
    }
    if (status->shield_value > 0) {
        rg_ui_text_fx(vbuf, (int)sizeof(vbuf), status->shield_value, 0);
        x = rg_ui_draw_status_chip(sheet, 3, x, y, "SH", vbuf, rg_ui_color(RG_UI_COLOR_MP));
    }
    if (status->weak_turns > 0) {
        snprintf(vbuf, sizeof(vbuf), "%d", status->weak_turns);
        x = rg_ui_draw_status_chip(sheet, 4, x, y, "WK", vbuf, rg_ui_color(RG_UI_COLOR_TEXT));
    }
    if (status->vulnerable_turns > 0) {
        snprintf(vbuf, sizeof(vbuf), "%d", status->vulnerable_turns);
        x = rg_ui_draw_status_chip(sheet, 5, x, y, "VU", vbuf, rg_ui_color(RG_UI_COLOR_DANGER));
    }
    return x;
}

/* A 9-slice dark-fantasy frame from ui8.png: a filled panel with a 2px ink+gold
 * trim, tiled from the corner/edge tiles. Degrades to a plain rect+line when
 * the sheet is missing. */
static void rg_ui_draw_frame9(int x, int y, int w, int h) {
    uint64_t sheet = rg_ui_ui8_sheet();
    int i;

    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    if (sheet == 0) {
        riv_draw_rect_line(x, y, w, h, rg_ui_color(RG_UI_COLOR_GOLD));
        return;
    }
    for (i = 8; i < w - 8; i += 8) {
        riv_draw_sprite(4, sheet, x + i, y, 1, 1, 1, 1);
        riv_draw_sprite(5, sheet, x + i, y + h - 8, 1, 1, 1, 1);
    }
    for (i = 8; i < h - 8; i += 8) {
        riv_draw_sprite(6, sheet, x, y + i, 1, 1, 1, 1);
        riv_draw_sprite(7, sheet, x + w - 8, y + i, 1, 1, 1, 1);
    }
    riv_draw_sprite(0, sheet, x, y, 1, 1, 1, 1);
    riv_draw_sprite(1, sheet, x + w - 8, y, 1, 1, 1, 1);
    riv_draw_sprite(2, sheet, x, y + h - 8, 1, 1, 1, 1);
    riv_draw_sprite(3, sheet, x + w - 8, y + h - 8, 1, 1, 1, 1);
}

/*
 * The small-panel frame: a filled panel with a 2px trim (ink outside, `border`
 * inside) and a 1px drop shadow pressed out to the bottom-right, so it reads as
 * a plate lifted off the painted backdrop. The trim is drawn with rectangle
 * fills — that is what lets a 6px-wide panel be framed at all, and what lets a
 * focused panel recolour its edge — and chrome8.png supplies only the corner
 * caps and the studs that march along each edge. Same canonical colours as the
 * 8x8 `ui8.png` frame, so small and large panels belong to the same kit.
 *
 * Callers below pass RG_UI_PAL_TRIM for the neutral edge; a focused panel
 * passes its highlight. Degrades to a bare rect+line when chrome8.png is
 * missing (AGENTS.md gotcha).
 */
static void rg_ui_draw_panel_frame(int x, int y, int w, int h, uint32_t border) {
    uint64_t sheet = rg_ui_chrome_sheet();
    int i;

    if (w <= 0 || h <= 0) {
        return;
    }
    /* Shadow first so the panel paints over it, offset one pixel down-right. */
    riv_draw_rect_fill(x + 1, y + h, w - 1, 1, RG_UI_PAL_SHADOW);
    riv_draw_rect_fill(x + w, y + 1, 1, h - 1, RG_UI_PAL_SHADOW);

    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    if (sheet == 0) {
        riv_draw_rect_line(x, y, w, h, border);
        return;
    }
    /* 2px trim. */
    riv_draw_rect_line(x, y, w, h, RG_UI_PAL_SHADOW);
    if (w > 2 && h > 2) {
        riv_draw_rect_line(x + 1, y + 1, w - 2, h - 2, border);
    }
    /* Ornaments: the 8x8 caps need a 16x16 panel to sit without overlapping. */
    if (w >= 16 && h >= 16) {
        for (i = 8; i < w - 8; i += 8) {
            riv_draw_sprite(RG_UI_CHROME_TOP, sheet, x + i, y, 1, 1, 1, 1);
            riv_draw_sprite(RG_UI_CHROME_BOTTOM, sheet, x + i, y + h - 8, 1, 1, 1, 1);
        }
        for (i = 8; i < h - 8; i += 8) {
            riv_draw_sprite(RG_UI_CHROME_LEFT, sheet, x, y + i, 1, 1, 1, 1);
            riv_draw_sprite(RG_UI_CHROME_RIGHT, sheet, x + w - 8, y + i, 1, 1, 1, 1);
        }
        riv_draw_sprite(RG_UI_CHROME_TL, sheet, x, y, 1, 1, 1, 1);
        riv_draw_sprite(RG_UI_CHROME_TR, sheet, x + w - 8, y, 1, 1, 1, 1);
        riv_draw_sprite(RG_UI_CHROME_BL, sheet, x, y + h - 8, 1, 1, 1, 1);
        riv_draw_sprite(RG_UI_CHROME_BR, sheet, x + w - 8, y + h - 8, 1, 1, 1, 1);
    }
}

/* The neutral small-panel frame. */
static void rg_ui_draw_frame9_trim2(int x, int y, int w, int h) {
    rg_ui_draw_panel_frame(x, y, w, h, RG_UI_PAL_TRIM);
}

/*
 * Clean 1px solid panel frame with a subtle 1px drop shadow and no chrome8.png
 * edge studs, used for all shop and armor reward panels.
 */
static void rg_ui_draw_clean_frame(int x, int y, int w, int h, uint32_t border) {
    if (w <= 0 || h <= 0) {
        return;
    }
    riv_draw_rect_fill(x + 1, y + h, w - 1, 1, RG_UI_PAL_SHADOW);
    riv_draw_rect_fill(x + w, y + 1, 1, h - 1, RG_UI_PAL_SHADOW);
    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(x, y, w, h, border);
}

/*
 * The list cursor: a gold arrowhead from chrome8.png, drawn in place of the
 * old `>` glyph (ADR-0009). Both helpers take the marker's top-left corner and
 * fall back to the glyph when the sheet is missing. `_small` is the 3x3
 * diamond used on tight rows (the traits list) where an 8x8 arrow would bleed
 * into the row below.
 */
static void rg_ui_draw_marker(int x, int y) {
    uint64_t sheet = rg_ui_chrome_sheet();

    if (sheet != 0) {
        riv_draw_sprite(RG_UI_CHROME_CURSOR, sheet, x, y, 1, 1, 1, 1);
    } else {
        riv_draw_text(">", RG_UI_FONT_HEAD, RIV_TOPLEFT, x, y, 1, RG_UI_PAL_HIGHLIGHT);
    }
}

static void rg_ui_draw_marker_small(int x, int y) {
    uint64_t sheet = rg_ui_chrome_sheet();

    if (sheet != 0) {
        riv_draw_sprite(RG_UI_CHROME_DIAMOND, sheet, x, y, 1, 1, 1, 1);
    } else {
        riv_draw_text(">", RG_UI_FONT_BODY, RIV_TOPLEFT, x, y, 1, RG_UI_PAL_HIGHLIGHT);
    }
}

/*
 * A section rule: a 1px stone line with a gold diamond at its centre, drawn
 * from `cx - half_w` to `cx + half_w`. Separates a panel header from its body
 * with less weight than a full ribbon. The diamond is a 3x3 ornament inside an
 * 8x8 cell, so it straddles the line by one pixel either side.
 */
static void rg_ui_draw_rule(int cx, int y, int half_w) {
    uint64_t sheet = rg_ui_chrome_sheet();

    if (half_w <= 0) {
        return;
    }
    riv_draw_rect_fill(cx - half_w, y, half_w * 2, 1, RG_UI_PAL_BORDER);
    if (sheet != 0) {
        riv_draw_sprite(RG_UI_CHROME_DIAMOND, sheet, cx - 3, y - 3, 1, 1, 1, 1);
    }
}

/* Copies at most `max_chars` characters of `src` into `dst`, NUL-terminating. */
static void rg_ui_copy_trunc(char *dst, int dst_size, const char *src, int max_chars) {
    int i = 0;

    if (dst_size <= 0) {
        return;
    }
    while (i < max_chars && i < dst_size - 1 && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

/*
 * The run's status line, shared by both shop pages: wins, lives left, round
 * and the shop's purse. Sits on a dark top strip (y=0..9) with 8x8 chrome
 * icons (trophy, heart, crossed swords, coin), falling back to text labels
 * when chrome8.png is absent.
 */
static void rg_ui_draw_shop_header(const rg_ui_shop_t *state, const rg_game_run_t *run) {
    int shown_sp =
        (state->shown_skill_points >= 0) ? state->shown_skill_points : run->shop.skill_points;
    bool has_icons = (rg_ui_chrome_sheet() != 0);
    int icon_y = 1;

    riv_draw_rect_fill(0, 0, RG_UI_SCREEN_WIDTH, 9, RG_UI_PAL_SHADOW);
    riv_draw_rect_fill(0, 9, RG_UI_SCREEN_WIDTH, 1, RG_UI_PAL_BORDER);

    if (has_icons) {
        rg_ui_draw_chrome_icon(RG_UI_CHROME_TROPHY, 4, icon_y);
        riv_draw_text(riv_tprintf("%d/%d", run->rounds_won, run->target_wins), RG_UI_FONT_BODY,
                      RIV_TOPLEFT, 14, RG_UI_SHOP_HEADER_Y, 1, rg_ui_color(RG_UI_COLOR_TEXT));

        rg_ui_draw_chrome_icon(RG_UI_CHROME_HEART, 58, icon_y);
        riv_draw_text(riv_tprintf("%d/%d", run->lives, run->max_lives), RG_UI_FONT_BODY,
                      RIV_TOPLEFT, 68, RG_UI_SHOP_HEADER_Y, 1,
                      rg_ui_color(run->lives <= 1 ? RG_UI_COLOR_DANGER : RG_UI_COLOR_TEXT));

        rg_ui_draw_chrome_icon(RG_UI_CHROME_SWORDS, 114, icon_y);
        riv_draw_text(riv_tprintf("RND %d", run->current_round), RG_UI_FONT_BODY, RIV_TOPLEFT, 124,
                      RG_UI_SHOP_HEADER_Y, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    } else {
        riv_draw_text(riv_tprintf("WINS %d/%d", run->rounds_won, run->target_wins), RG_UI_FONT_BODY,
                      RIV_TOPLEFT, 3, RG_UI_SHOP_HEADER_Y, 1, rg_ui_color(RG_UI_COLOR_TEXT));
        riv_draw_text(riv_tprintf("LIVES %d/%d", run->lives, run->max_lives), RG_UI_FONT_BODY,
                      RIV_TOPLEFT, 64, RG_UI_SHOP_HEADER_Y, 1,
                      rg_ui_color(run->lives <= 1 ? RG_UI_COLOR_DANGER : RG_UI_COLOR_TEXT));
        riv_draw_text(riv_tprintf("ROUND %d", run->current_round), RG_UI_FONT_BODY, RIV_TOPLEFT,
                      128, RG_UI_SHOP_HEADER_Y, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }

    if (run->shop.config != NULL) {
        /* The purse ticks towards its new value instead of teleporting, so a
         * purchase reads as money leaving. */
        char sp_buf[16];
        int sp_w;

        riv_snprintf(sp_buf, sizeof(sp_buf), "%d SP", shown_sp);
        sp_w = (int)strlen(sp_buf) * rg_ui_font_advance(RG_UI_FONT_BODY);
        if (has_icons) {
            rg_ui_draw_chrome_icon(RG_UI_CHROME_COIN, RG_UI_SCREEN_WIDTH - 4 - sp_w - 10, icon_y);
        }
        riv_draw_text(sp_buf, RG_UI_FONT_BODY, RIV_TOPRIGHT, RG_UI_SCREEN_WIDTH - 4,
                      RG_UI_SHOP_HEADER_Y, 1, rg_ui_color(RG_UI_COLOR_GOLD));
    }
}

typedef struct {
    const char *key;
    const char *action;
    rg_ui_color_t key_color;
} rg_ui_key_hint_t;

/*
 * Shared bottom command bar (y=125..135) across all shop views: a 1px border,
 * dark backing strip, and evenly spaced KEY:action hints with distinct keycap
 * colouring.
 */
static void rg_ui_draw_footer_hints(const rg_ui_key_hint_t *hints, int count, int gap) {
    int adv = rg_ui_font_advance(RG_UI_FONT_BODY);
    int total_w = 0;
    int x;
    int i;

    riv_draw_rect_fill(0, 125, RG_UI_SCREEN_WIDTH, RG_UI_SCREEN_HEIGHT - 125, RG_UI_PAL_SHADOW);
    riv_draw_rect_fill(0, 125, RG_UI_SCREEN_WIDTH, 1, RG_UI_PAL_BORDER);

    if (hints == NULL || count <= 0) {
        return;
    }

    for (i = 0; i < count; i++) {
        int chars = (int)strlen(hints[i].key) + 1 + (int)strlen(hints[i].action);
        total_w += chars * adv;
    }
    total_w += (count - 1) * gap;

    if (total_w > RG_UI_SCREEN_WIDTH - 6 && count > 1) {
        int text_w = total_w - (count - 1) * gap;
        gap = (RG_UI_SCREEN_WIDTH - 6 - text_w) / (count - 1);
        if (gap < 2) {
            gap = 2;
        }
        total_w = text_w + (count - 1) * gap;
    }

    x = (RG_UI_SCREEN_WIDTH - total_w) / 2;
    for (i = 0; i < count; i++) {
        int key_len = (int)strlen(hints[i].key);
        int act_len = (int)strlen(hints[i].action);

        riv_draw_text(hints[i].key, RG_UI_FONT_BODY, RIV_TOPLEFT, x, RG_UI_SHOP_KEY_Y, 1,
                      rg_ui_color(hints[i].key_color));
        riv_draw_text(riv_tprintf(":%s", hints[i].action), RG_UI_FONT_BODY, RIV_TOPLEFT,
                      x + key_len * adv, RG_UI_SHOP_KEY_Y, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        x += (key_len + 1 + act_len) * adv + gap;
    }
}

/*
 * Folder-style tab bar (y=11..20) shared by both shop pages, sitting 1px below
 * the header divider (y=9) with the active tab breaking the baseline at y=20.
 */
static void rg_ui_draw_shop_tabs(const rg_ui_shop_t *state) {
    static const struct {
        const char *label;
        int x;
        int w;
    } tabs[RG_UI_SHOP_PAGE_COUNT] = {
        {"MARKET", 3, 40},
        {"GEAR", 45, 32},
    };
    int adv = rg_ui_font_advance(RG_UI_FONT_BODY);
    int i;

    riv_draw_rect_fill(3, 20, RG_UI_SCREEN_WIDTH - 6, 1, RG_UI_PAL_BORDER);

    for (i = 0; i < RG_UI_SHOP_PAGE_COUNT; i++) {
        bool active = (state->page == i);
        int top = active ? 11 : 12;
        int h = active ? 10 : 8;
        int text_y = active ? 13 : 14;
        int x = tabs[i].x;
        int w = tabs[i].w;
        uint32_t border = rg_ui_color(active ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_BORDER);
        uint32_t fill = active ? rg_ui_color(RG_UI_COLOR_PANEL) : RG_UI_PAL_SHADOW;
        uint32_t text_col = rg_ui_color(active ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_TEXT_DIM);

        riv_draw_rect_fill(x + 1, top + 1, w - 2, h - 1, fill);
        riv_draw_rect_fill(x + 1, top, w - 2, 1, border);
        riv_draw_rect_fill(x, top + 1, 1, h - 1, border);
        riv_draw_rect_fill(x + w - 1, top + 1, 1, h - 1, border);
        riv_draw_text(tabs[i].label, RG_UI_FONT_BODY, RIV_TOP, x + w / 2, text_y, 1, text_col);
    }

    riv_draw_text("Q/E", RG_UI_FONT_BODY, RIV_TOPRIGHT, RG_UI_SCREEN_WIDTH - 4 - 4 * adv, 13, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_text(":TAB", RG_UI_FONT_BODY, RIV_TOPRIGHT, RG_UI_SCREEN_WIDTH - 4, 13, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}

/*
 * Persistent left Hero Summary panel shared by MARKET, HERO & GEAR, and the
 * full-screen Armor Reward view.
 */
static void rg_ui_draw_hero_summary(const rg_player_t *player, int x, int y, int w, int h) {
    char buf[32];
    char value[16];
    int i;

    rg_ui_draw_clean_frame(x, y, w, h, rg_ui_color(RG_UI_COLOR_BORDER));

    riv_draw_rect_fill(x + 4, y + 3, 34, 34, rg_ui_color(RG_UI_COLOR_BG));
    riv_draw_rect_line(x + 4, y + 3, 34, 34, rg_ui_color(RG_UI_COLOR_BORDER));
    if (rg_ui_char_sheet() != 0) {
        riv_draw_sprite(0, rg_ui_char_sheet(), x + 5, y + 4, 1, 1, 1, 1);
    }

    rg_ui_draw_text_plain("LV", RG_UI_FONT_BODY, RIV_CENTER, x + 46, y + 12, 1,
                          rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    rg_ui_draw_text_plain(riv_tprintf("%d", player->level), RG_UI_FONT_BODY, RIV_CENTER, x + 46,
                          y + 19, 1, rg_ui_color(RG_UI_COLOR_TEXT));

    rg_ui_copy_trunc(buf, (int)sizeof(buf), player->character_class_name,
                     (w - 4) / rg_ui_font_advance(RG_UI_FONT_BODY));
    rg_ui_draw_text_plain(buf, RG_UI_FONT_BODY, RIV_CENTER, x + w / 2, y + 38, 1,
                          rg_ui_color(RG_UI_COLOR_GOLD));

    rg_ui_draw_rule(x + w / 2, y + 44, 22);

    for (i = 0; i < RG_UI_STAT_COUNT; i++) {
        rg_ui_stat_t stat = (rg_ui_stat_t)i;
        int sy = y + 46 + i * 7;

        if (i % 2 == 1) {
            riv_draw_rect_fill(x + 2, sy - 1, w - 4, 7, rg_ui_color(RG_UI_COLOR_BG));
        }
        rg_ui_stat_text(value, (int)sizeof(value), rg_ui_stat_value(player, stat), stat);
        rg_ui_draw_text_plain(rg_ui_stat_label(stat), RG_UI_FONT_BODY, RIV_TOPLEFT, x + 4, sy, 1,
                              rg_ui_stat_color(stat));
        rg_ui_draw_text_plain(value, RG_UI_FONT_BODY, RIV_TOPRIGHT, x + w - 4, sy, 1,
                              rg_ui_color(RG_UI_COLOR_TEXT));
    }
}

/* Frames the shop's action flash and refresh sweep last. */
#define RG_UI_SHOP_FLASH_FRAMES 4
#define RG_UI_SHOP_SWEEP_FRAMES 6

/*
 * True while the row/slot the last accepted command touched should still be
 * lit. `row`/`column` identify what is being drawn; a command records the
 * column it fired from and the rows it moved between, so a purchase lights
 * both the offer it came from and the slot it landed in.
 */
static bool rg_ui_shop_slot_flashed(const rg_ui_shop_t *state, int column, int row,
                                    uint64_t frame) {
    if (!rg_fx_running(state->action_frame, frame, RG_UI_SHOP_FLASH_FRAMES)) {
        return false;
    }
    if (state->action_column != column) {
        return false;
    }
    return row == state->action_row || row == state->action_dst_row;
}

static const char *rg_ui_armor_rarity_label(int level) {
    if (level <= 1) {
        return "COMMON";
    }
    if (level == 2) {
        return "UNCOMMON";
    }
    if (level == 3) {
        return "RARE";
    }
    if (level == 4) {
        return "EPIC";
    }
    return "LEGEND";
}

static uint32_t rg_ui_armor_rarity_color(int level, bool border) {
    if (level <= 1) {
        return border ? RG_UI_PAL_BORDER : RG_UI_PAL_TEXT_DIM;
    }
    if (level == 2) {
        return border ? 26 : RG_UI_PAL_STAT_HP;
    }
    if (level == 3) {
        return border ? 29 : RG_UI_PAL_MP;
    }
    if (level == 4) {
        return RG_UI_PAL_STAT_MAG;
    }
    return border ? RG_UI_PAL_HIGHLIGHT : RG_UI_PAL_GOLD;
}

static uint32_t rg_ui_armor_sprite_id(const rg_armor_t *armor) {
    int slot;
    int art;

    if (armor == NULL) {
        return 0;
    }
    slot = (int)armor->slot;
    if (slot < 0 || slot >= RG_ARMOR_SLOT_COUNT) {
        slot = 0;
    }
    art = armor->art_index;
    if (art < 0) {
        art = 0;
    }
    /* equipment16.png is 128x16 (8 tiles: 0..3 armor slots, 4..7 weapons). */
    if (slot >= RG_ARMOR_SLOT_WEAPON1) {
        return (uint32_t)(4 + ((slot - 4 + art) % 4));
    }
    return (uint32_t)slot;
}

static void rg_ui_draw_armor_card(const rg_ui_shop_t *state, const rg_armor_t *armor, int index,
                                  int x, int y, int w, int h, uint64_t frame) {
    bool selected = (state->armor_index == index);
    uint32_t rarity_border = rg_ui_armor_rarity_color(armor->level, true);
    uint32_t rarity_text = rg_ui_armor_rarity_color(armor->level, false);
    uint64_t sheet = rg_ui_equip_sheet();
    char name[RG_ARMOR_NAME_MAX];
    char tier[24];
    int text_cols = (w - 24) / rg_ui_font_advance(RG_UI_FONT_BODY);
    int shown = 0;
    int i;

    rg_ui_draw_clean_frame(x, y, w, h,
                           selected ? rg_ui_color(RG_UI_COLOR_HIGHLIGHT) : rarity_border);
    if (selected && (state->armor_modal ? rg_ui_cursor_on(frame) : true)) {
        riv_draw_rect_line(x + 1, y + 1, w - 2, h - 2, rarity_border);
    }

    if (sheet != 0) {
        riv_draw_rect_line(x + 2, y + 2, 18, 18, rarity_border);
        riv_draw_sprite(rg_ui_armor_sprite_id(armor), sheet, x + 3, y + 3, 1, 1, 1, 1);
    }

    rg_ui_copy_trunc(name, (int)sizeof(name), armor->display_name, text_cols);
    rg_ui_draw_text_plain(name, RG_UI_FONT_BODY, RIV_TOPLEFT, x + 22, y + 3, 1, rarity_text);
    riv_snprintf(tier, sizeof(tier), "L%d %s", armor->level,
                 rg_ui_armor_rarity_label(armor->level));
    rg_ui_copy_trunc(tier, (int)sizeof(tier), tier, text_cols);
    rg_ui_draw_text_plain(tier, RG_UI_FONT_BODY, RIV_TOPLEFT, x + 22, y + 11, 1, rarity_text);
    riv_draw_rect_fill(x + 4, y + 20, w - 8, 1, RG_UI_PAL_BORDER);

    for (i = 0; i < RG_UI_STAT_COUNT && shown < 7; i++) {
        rg_ui_stat_t stat = (rg_ui_stat_t)i;
        rg_fx_t val = rg_ui_armor_stat(armor, stat);
        char buf[16];
        int sy;

        if (val == 0) {
            continue;
        }
        sy = y + 22 + shown * 7;
        rg_ui_stat_text(buf, (int)sizeof(buf), val, stat);
        rg_ui_draw_text_plain(rg_ui_stat_label(stat), RG_UI_FONT_BODY, RIV_TOPLEFT, x + 4, sy, 1,
                              rg_ui_stat_color(stat));
        rg_ui_draw_text_plain(riv_tprintf("+%s", buf), RG_UI_FONT_BODY, RIV_TOPRIGHT, x + w - 4, sy,
                              1, rg_ui_color(RG_UI_COLOR_TEXT));
        shown++;
    }
    if (shown == 0) {
        rg_ui_draw_text_plain("No bonuses", RG_UI_FONT_BODY, RIV_CENTER, x + w / 2, y + 40, 1,
                              rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }
}

/* Compact non-zero stat summary for the armor comparison strip. */
static void rg_ui_format_armor_summary(char *buf, int size, const rg_armor_t *item) {
    int pos = 0;
    int i;

    if (size <= 0) {
        return;
    }
    buf[0] = '\0';
    for (i = 0; i < RG_UI_STAT_COUNT && pos < size - 1; i++) {
        rg_ui_stat_t stat = (rg_ui_stat_t)i;
        rg_fx_t val = rg_ui_armor_stat(item, stat);
        char vbuf[16];
        int written;

        if (val <= 0) {
            continue;
        }
        rg_ui_stat_text(vbuf, (int)sizeof(vbuf), val, stat);
        written = riv_snprintf(buf + pos, (size_t)(size - pos), "%s+%s%s", pos > 0 ? " " : "", vbuf,
                               rg_ui_stat_label(stat));
        if (written < 0 || pos + written >= size) {
            break;
        }
        pos += written;
    }
    if (pos == 0) {
        rg_ui_copy_trunc(buf, size, "No bonuses", size - 1);
    }
}

/* Dedicated full-screen Armor Reward view (no header/tabs/shop behind it). */
static void rg_ui_draw_shop_armor_modal(const rg_ui_shop_t *state, const rg_game_run_t *run,
                                        uint64_t frame) {
    int i;

    riv_draw_text("CHOOSE A REWARD", RG_UI_FONT_HEAD, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 4, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    rg_ui_draw_rule(RG_UI_SCREEN_WIDTH / 2, 13, 70);

    rg_ui_draw_hero_summary(&run->player, 3, 16, 54, 106);

    for (i = 0; i < RG_UI_SHOP_ARMOR_CHOICES && i < run->armor_choice_count; i++) {
        rg_ui_draw_armor_card(state, &run->armor_choices[i], i, 60 + i * 60, 16, 57, 76, frame);
    }
    if (run->armor_choice_count <= 0) {
        riv_draw_text("NO REWARD AVAILABLE", RG_UI_FONT_BODY, RIV_CENTER, 148, 50, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }

    /* Bottom-right comparison + build strip (x=60, y=95, w=177, h=27). */
    rg_ui_draw_clean_frame(60, 95, 177, 27, rg_ui_color(RG_UI_COLOR_BORDER));
    if (run->armor_choice_count > 0) {
        int sel = (state->armor_index >= 0 && state->armor_index < run->armor_choice_count)
                      ? state->armor_index
                      : 0;
        rg_armor_slot_t slot = run->armor_choices[sel].slot;
        const rg_armor_opt_t *eq = &run->player.equipment[slot];

        riv_draw_text(riv_tprintf("EQUIPPED (%s):", rg_ui_shop_slot_abbrev(slot)), RG_UI_FONT_BODY,
                      RIV_TOPLEFT, 64, 98, 1, rg_ui_color(RG_UI_COLOR_GOLD));
        if (!eq->present) {
            riv_draw_text("NONE", RG_UI_FONT_BODY, RIV_TOPLEFT, 64, 106, 1,
                          rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        } else {
            char line[32];

            rg_ui_copy_trunc(line, (int)sizeof(line), eq->item.display_name, 15);
            riv_draw_text(line, RG_UI_FONT_BODY, RIV_TOPLEFT, 64, 106, 1,
                          rg_ui_color(RG_UI_COLOR_TEXT));
            rg_ui_format_armor_summary(line, (int)sizeof(line), &eq->item);
            rg_ui_copy_trunc(line, (int)sizeof(line), line, 15);
            riv_draw_text(line, RG_UI_FONT_BODY, RIV_TOPLEFT, 64, 114, 1,
                          rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        }
    }

    for (i = 0; i < RG_UI_SHOP_ROWS; i++) {
        int sx = 145 + i * 18;
        int sy = 102;
        const rg_skill_def_t *skill =
            rg_ui_shop_slot_skill(&run->shop, &run->player, RG_UI_SHOP_COLUMN_BUILD, i);

        riv_draw_rect_fill(sx - 1, sy - 1, RG_UI_SKILL_ICON_SIZE + 2, RG_UI_SKILL_ICON_SIZE + 2,
                           rg_ui_color(RG_UI_COLOR_PANEL));
        riv_draw_rect_line(sx - 1, sy - 1, RG_UI_SKILL_ICON_SIZE + 2, RG_UI_SKILL_ICON_SIZE + 2,
                           rg_ui_color(RG_UI_COLOR_BORDER));
        if (skill != NULL) {
            rg_ui_draw_skill_icon(skill, sx, sy);
        } else {
            riv_draw_rect_fill(sx + RG_UI_SKILL_ICON_SIZE / 2 - 2,
                               sy + RG_UI_SKILL_ICON_SIZE / 2 - 2, 4, 4,
                               rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        }
    }

    if (run->armor_choice_count > 0) {
        static const rg_ui_key_hint_t hints[] = {
            {"LEFT/RIGHT", "select", RG_UI_COLOR_GOLD},
            {"Z/ENTER", "equip", RG_UI_COLOR_HIGHLIGHT},
        };
        rg_ui_draw_footer_hints(hints, 2, 14);
    } else {
        static const rg_ui_key_hint_t hints[] = {
            {"ENTER", "close", RG_UI_COLOR_HIGHLIGHT},
        };
        rg_ui_draw_footer_hints(hints, 1, 0);
    }
}

/* Draw a single 16x16 icon slot with cursor/highlight for the given (column,row). */
static void rg_ui_draw_skill_icon_slot(const rg_ui_shop_t *state, const rg_skill_def_t *skill,
                                       int column, int row, int x, int y, bool frozen,
                                       uint64_t frame) {
    bool is_cursor = (state->column == column && state->row == row && !state->armor_modal);
    bool is_held = state->holding && state->hold_column == column && state->hold_row == row;
    bool flashed = rg_ui_shop_slot_flashed(state, column, row, frame);
    uint32_t color = is_cursor ? rg_ui_color(is_held ? RG_UI_COLOR_GOLD : RG_UI_COLOR_HIGHLIGHT)
                               : rg_ui_color(frozen ? RG_UI_COLOR_MP : RG_UI_COLOR_BORDER);

    /* Background panel. */
    riv_draw_rect_fill(x - 1, y - 1, RG_UI_SKILL_ICON_SIZE + 2, RG_UI_SKILL_ICON_SIZE + 2,
                       rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(x - 1, y - 1, RG_UI_SKILL_ICON_SIZE + 2, RG_UI_SKILL_ICON_SIZE + 2, color);

    if (frozen && !is_held) {
        riv_draw_rect_line(x - 2, y - 2, RG_UI_SKILL_ICON_SIZE + 4, RG_UI_SKILL_ICON_SIZE + 4,
                           rg_ui_color(RG_UI_COLOR_MP));
    }

    /* A slot the market just touched lights its frame gold for a few frames. */
    if (flashed) {
        riv_draw_rect_line(x - 1, y - 1, RG_UI_SKILL_ICON_SIZE + 2, RG_UI_SKILL_ICON_SIZE + 2,
                           rg_ui_color(RG_UI_COLOR_GOLD));
    }
    if (is_held) {
        /* A skill held for a transfer keeps a golden frame even without the
         * cursor, so "what am I carrying" survives any amount of navigating. */
        riv_draw_rect_line(x - 2, y - 2, RG_UI_SKILL_ICON_SIZE + 4, RG_UI_SKILL_ICON_SIZE + 4,
                           rg_ui_color(RG_UI_COLOR_GOLD));
    }

    if (skill != NULL) {
        rg_ui_draw_skill_icon(skill, x, y);
    } else {
        riv_draw_rect_fill(x + RG_UI_SKILL_ICON_SIZE / 2 - 2, y + RG_UI_SKILL_ICON_SIZE / 2 - 2, 4,
                           4, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }

    if (frozen) {
        riv_draw_rect_fill(x + RG_UI_SKILL_ICON_SIZE - 5, y, 5, 7, RG_UI_PAL_SHADOW);
        rg_ui_draw_text_plain("F", RG_UI_FONT_BODY, RIV_TOPLEFT, x + RG_UI_SKILL_ICON_SIZE - 4,
                              y + 1, 1, rg_ui_color(RG_UI_COLOR_MP));
    }
}

/*
 * The skill tooltip states a skill's combat worth: the damage the current build
 * would deal, what scales it, what it inflicts — and held SHIFT swaps the
 * scaling badges for the full formula. The band fits a name line plus five
 * body rows, focusing on numbers instead of flavour text.
 */

/* One run colour per effect type: shield blue, burn orange, poison green,
 * bleed red, vulnerable purple, weak grey. Snapped to the ramp, five of the
 * six land on a stat colour. */
static uint32_t rg_ui_effect_color(const char *effect_type) {
    if (effect_type == NULL) {
        return rg_ui_color(RG_UI_COLOR_TEXT_DIM);
    }
    if (strcmp(effect_type, "shield") == 0) { /* #3498db */
        return RG_UI_PAL_STAT_MP;
    }
    if (strcmp(effect_type, "burn") == 0) { /* #e67e22 */
        return RG_UI_PAL_STAT_ATK;
    }
    if (strcmp(effect_type, "poison") == 0) { /* #2ecc71 */
        return RG_UI_PAL_STAT_HP;
    }
    if (strcmp(effect_type, "bleed") == 0) { /* #e74c3c */
        return RG_UI_PAL_STAT_CRIT;
    }
    if (strcmp(effect_type, "vulnerable") == 0) { /* #9b59b6 */
        return RG_UI_PAL_STAT_MAG;
    }
    if (strcmp(effect_type, "weak") == 0) { /* #95a5a6 */
        return RG_UI_PAL_WEAK;
    }
    return rg_ui_color(RG_UI_COLOR_TEXT_DIM);
}

/* One coloured run of a tooltip line. */
typedef struct {
    const char *text;
    uint32_t color;
} rg_ui_seg_t;

static void rg_ui_upper_copy(char *dst, int size, const char *src) {
    int i = 0;

    if (size <= 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    while (src[i] != '\0' && i < size - 1) {
        char c = src[i];
        dst[i] = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
        i++;
    }
    dst[i] = '\0';
}

/*
 * Draws the runs left to right in the body face without drop shadow. A run
 * that would cross `max_x` wraps onto the next line rather than being clipped —
 * the badges stay whole words — and `lines` caps the rows used, so a long
 * tooltip can never spill out of the band. Returns the rows it took.
 */
static int rg_ui_draw_segments(int x, int y, int max_x, int line_h, int lines,
                               const rg_ui_seg_t *segs, int count) {
    int advance = rg_ui_font_advance(RG_UI_FONT_BODY);
    int cx = x;
    int row = 0;
    int i;

    for (i = 0; i < count && row < lines; i++) {
        int width = (int)strlen(segs[i].text) * advance;

        if (cx > x && cx + width > max_x) {
            cx = x;
            y += line_h;
            row++;
        }
        if (cx + width > max_x) {
            break; /* one run wider than the band: stop rather than spill */
        }
        rg_ui_draw_text_plain(segs[i].text, RG_UI_FONT_BODY, RIV_TOPLEFT, cx, y, 1, segs[i].color);
        cx += width;
    }
    return row + 1;
}

/* Line height of the tooltip's body: 6px glyph + 2px breathing room. */
static const char *rg_ui_effect_cond_tag(rg_effect_condition_t cond) {
    switch (cond) {
    case RG_EFF_COND_SLOT0:
        return "[S1] ";
    case RG_EFF_COND_SLOT_LAST:
        return "[SL] ";
    case RG_EFF_COND_IF_BURN:
        return "[IF:BRN] ";
    case RG_EFF_COND_IF_BLEED:
        return "[IF:BLD] ";
    case RG_EFF_COND_IF_POISON:
        return "[IF:PSN] ";
    case RG_EFF_COND_IF_SHIELD:
        return "[IF:SHD] ";
    case RG_EFF_COND_IF_WEAK:
        return "[IF:WK] ";
    case RG_EFF_COND_IF_VULN:
        return "[IF:VLN] ";
    default:
        return "";
    }
}

#define RG_UI_TOOLTIP_LINE_H 8
/* Body rows the description band fits under the skill's name + divider. */
#define RG_UI_TOOLTIP_LINES 4

static void rg_ui_draw_skill_tooltip(const rg_skill_def_t *skill, const rg_stats_t *stats,
                                     bool details, int x, int y, int columns) {
    char dmg_num[16];
    char dmg_seg[20];
    char cost[16];
    char pct_p[16];
    char pct_m[16];
    char amt_p[16];
    char amt_m[16];
    char val_p[20];
    char val_m[20];
    char eff_num[16];
    char eff_amt[20];
    char eff_type[24];
    /* Widest line: "FORMULA " + 2x (pct + stat + val) = 7 runs. */
    rg_ui_seg_t segs[8];
    rg_fx_t physical = 0;
    rg_fx_t magic = 0;
    int advance = rg_ui_font_advance(RG_UI_FONT_BODY);
    int max_x = x + columns * advance;
    bool is_physical;
    int rows;
    int count;
    int i;

    if (skill == NULL) {
        return;
    }
    is_physical = rg_skill_is_physical(skill);
    rg_damage_calculate_raw_parts(skill, stats, &physical, &magic);

    /* Line 1 — what this build would deal, with MP cost right-aligned. */
    rg_ui_text_fx(dmg_num, (int)sizeof(dmg_num), physical + magic, 0);
    riv_snprintf(dmg_seg, sizeof(dmg_seg), "%s ", dmg_num);
    count = 0;
    segs[count++] = (rg_ui_seg_t){"DMG ", rg_ui_color(RG_UI_COLOR_TEXT_DIM)};
    segs[count++] = (rg_ui_seg_t){dmg_seg, rg_ui_color(RG_UI_COLOR_TEXT)};
    segs[count++] = (rg_ui_seg_t){is_physical ? "PHYS" : "MAGIC",
                                  rg_ui_stat_color(is_physical ? RG_UI_STAT_ATK : RG_UI_STAT_MAG)};
    rows = rg_ui_draw_segments(x, y, max_x, RG_UI_TOOLTIP_LINE_H, 1, segs, count);
    if (!details) {
        rg_ui_text_fx(cost, (int)sizeof(cost), rg_fx_from_double(skill->mp_cost), 0);
        rg_ui_draw_text_plain("MP", RG_UI_FONT_BODY, RIV_TOPRIGHT, max_x, y, 1,
                              rg_ui_stat_color(RG_UI_STAT_MP));
        rg_ui_draw_text_plain(cost, RG_UI_FONT_BODY, RIV_TOPRIGHT, max_x - 3 * advance, y, 1,
                              rg_ui_color(RG_UI_COLOR_TEXT));
    }

    /* Line 2 — scaling tags, or the formula with this build's terms. */
    count = 0;
    segs[count++] =
        (rg_ui_seg_t){details ? "FORMULA " : "SCALE ", rg_ui_color(RG_UI_COLOR_TEXT_DIM)};
    if (skill->physical > 0) {
        if (details) {
            rg_ui_text_fx(pct_p, (int)sizeof(pct_p), rg_fx_from_double(skill->physical), 0);
            rg_ui_text_fx(amt_p, (int)sizeof(amt_p), physical, 1);
            riv_snprintf(pct_p, sizeof(pct_p), "%s%% ", pct_p);
            riv_snprintf(val_p, sizeof(val_p), "+%s", amt_p);
            segs[count++] = (rg_ui_seg_t){pct_p, rg_ui_color(RG_UI_COLOR_TEXT)};
            segs[count++] = (rg_ui_seg_t){"ATK ", rg_ui_stat_color(RG_UI_STAT_ATK)};
            segs[count++] = (rg_ui_seg_t){val_p, rg_ui_color(RG_UI_COLOR_TEXT)};
        } else {
            segs[count++] = (rg_ui_seg_t){"ATK", rg_ui_stat_color(RG_UI_STAT_ATK)};
        }
    }
    if (skill->magic > 0) {
        if (skill->physical > 0) {
            segs[count++] = (rg_ui_seg_t){details ? " " : " + ", rg_ui_color(RG_UI_COLOR_TEXT_DIM)};
        }
        if (details) {
            rg_ui_text_fx(pct_m, (int)sizeof(pct_m), rg_fx_from_double(skill->magic), 0);
            rg_ui_text_fx(amt_m, (int)sizeof(amt_m), magic, 1);
            riv_snprintf(pct_m, sizeof(pct_m), "%s%% ", pct_m);
            riv_snprintf(val_m, sizeof(val_m), "+%s", amt_m);
            segs[count++] = (rg_ui_seg_t){pct_m, rg_ui_color(RG_UI_COLOR_TEXT)};
            segs[count++] = (rg_ui_seg_t){"MAG ", rg_ui_stat_color(RG_UI_STAT_MAG)};
            segs[count++] = (rg_ui_seg_t){val_m, rg_ui_color(RG_UI_COLOR_TEXT)};
        } else {
            segs[count++] = (rg_ui_seg_t){"MAG", rg_ui_stat_color(RG_UI_STAT_MAG)};
        }
    }
    if (skill->physical <= 0 && skill->magic <= 0) {
        segs[count++] = (rg_ui_seg_t){"NONE", rg_ui_color(RG_UI_COLOR_TEXT_DIM)};
    }
    rows += rg_ui_draw_segments(x, y + rows * RG_UI_TOOLTIP_LINE_H, max_x, RG_UI_TOOLTIP_LINE_H, 2,
                                segs, count);

    /* Effects — scannable uppercase tags with bone-bright numbers. */
    for (i = 0; i < skill->effect_count && rows < RG_UI_TOOLTIP_LINES; i++, rows++) {
        const rg_skill_effect_t *effect = &skill->effects[i];
        const char *cond_tag = rg_ui_effect_cond_tag(effect->condition);
        int seg_count = 0;

        rg_ui_text_fx(eff_num, (int)sizeof(eff_num), rg_fx_from_double(effect->amount), 0);
        riv_snprintf(eff_amt, sizeof(eff_amt), "+%s ", eff_num);
        rg_ui_upper_copy(eff_type, (int)sizeof(eff_type), effect->effect_type);
        if (cond_tag[0] != '\0') {
            segs[seg_count++] = (rg_ui_seg_t){cond_tag, rg_ui_color(RG_UI_COLOR_GOLD)};
        }
        segs[seg_count++] = (rg_ui_seg_t){effect->target_self ? "SELF " : "TARGET ",
                                          rg_ui_color(RG_UI_COLOR_TEXT_DIM)};
        segs[seg_count++] = (rg_ui_seg_t){eff_amt, rg_ui_color(RG_UI_COLOR_TEXT)};
        segs[seg_count++] = (rg_ui_seg_t){eff_type, rg_ui_effect_color(effect->effect_type)};
        rg_ui_draw_segments(x, y + rows * RG_UI_TOOLTIP_LINE_H, max_x, RG_UI_TOOLTIP_LINE_H, 1,
                            segs, seg_count);
    }
}

/*
 * The MARKET tab (y=22..124): shared Hero Summary (x=3, y=22, w=54, h=102),
 * SHOP (5 icons y=29) + ROTATION (5 icons y=55) at x=61+i*20, live TRAITS
 * panel (x=165, y=22, w=72, h=50), and Skill Description (x=60, y=75, w=177,
 * h=49).
 */
static void rg_ui_draw_shop_skills(const rg_ui_shop_t *state, const rg_game_run_t *run,
                                   uint64_t frame) {
    const rg_skill_def_t *cursor_skill;
    char buf[64];
    int trait_ids[RG_MAX_CLASSES];
    int trait_count;
    const int label_x = 61;
    const int icon_x = 61;
    const int label_y_offers = 22;
    const int icon_y_offers = 29;
    const int label_y_build = 48;
    const int icon_y_build = 55;
    const int desc_x = 60;
    const int desc_y = 75;
    const int desc_w = 177;
    const int desc_h = 49;
    const int tip_x = 65;
    const int tip_right = 232;
    const int tip_cols = 33;
    int i;

    rg_ui_draw_hero_summary(&run->player, 3, 22, 54, 102);

    /* SHOP row label + 5 icons. */
    riv_draw_text("SHOP", RG_UI_FONT_BODY, RIV_TOPLEFT, label_x, label_y_offers, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    for (i = 0; i < RG_UI_SHOP_ROWS; i++) {
        const rg_skill_def_t *skill =
            rg_ui_shop_slot_skill(&run->shop, &run->player, RG_UI_SHOP_COLUMN_OFFERS, i);
        bool frozen = rg_skill_shop_is_frozen(&run->shop, i);
        rg_ui_draw_skill_icon_slot(state, skill, RG_UI_SHOP_COLUMN_OFFERS, i, icon_x + i * 20,
                                   icon_y_offers, frozen, frame);
    }

    /* Refresh sweep across the offer row. */
    if (state->action_kind == RG_UI_SHOP_COMMAND_REFRESH &&
        rg_fx_running(state->action_frame, frame, RG_UI_SHOP_SWEEP_FRAMES)) {
        int right = 160;
        int sweep = rg_fx_ramp(state->action_frame, frame, RG_UI_SHOP_SWEEP_FRAMES, 60, right);
        int x = (sweep > 10) ? sweep - 10 : 60;

        riv_draw_rect_fill(x, icon_y_offers - 1, 10, 20, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    }

    /* ROTATION row label + 5 icons. */
    riv_draw_text("ROTATION", RG_UI_FONT_BODY, RIV_TOPLEFT, label_x, label_y_build, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    for (i = 0; i < RG_UI_SHOP_ROWS; i++) {
        const rg_skill_def_t *skill =
            rg_ui_shop_slot_skill(&run->shop, &run->player, RG_UI_SHOP_COLUMN_BUILD, i);
        rg_ui_draw_skill_icon_slot(state, skill, RG_UI_SHOP_COLUMN_BUILD, i, icon_x + i * 20,
                                   icon_y_build, false, frame);
    }

    /* Live TRAITS panel (x=165, y=22, w=72, h=50). */
    rg_ui_draw_clean_frame(165, 22, 72, 50, rg_ui_color(RG_UI_COLOR_BORDER));
    riv_draw_text("TRAITS", RG_UI_FONT_BODY, RIV_TOPLEFT, 170, 25, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_rect_fill(169, 33, 64, 1, RG_UI_PAL_BORDER);

    trait_count = rg_ui_shop_build_trait_list(&run->player, trait_ids, RG_MAX_CLASSES);
    if (trait_count <= 0) {
        riv_draw_text("No traits", RG_UI_FONT_BODY, RIV_TOPLEFT, 169, 37, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    } else {
        for (i = 0; i < 5 && i < trait_count; i++) {
            int cid = trait_ids[i];
            const rg_trait_def_t *trait = rg_traits_get_for_class(cid);
            int c = rg_player_build_class_count(&run->player, cid);
            bool active = (trait != NULL && trait->tier_count > 0 && c >= trait->tiers[0].count);

            if (trait == NULL) {
                continue;
            }
            riv_snprintf(buf, sizeof(buf), "%s %d", trait->label, c);
            rg_ui_copy_trunc(buf, (int)sizeof(buf), buf, 12);
            rg_ui_draw_text_plain(buf, RG_UI_FONT_BODY, RIV_TOPLEFT, 169, 36 + i * 7, 1,
                                  rg_ui_color(active ? RG_UI_COLOR_GOLD : RG_UI_COLOR_TEXT));
        }
    }

    /* Skill description box (x=60, y=75, w=177, h=49). */
    cursor_skill = rg_ui_shop_slot_skill(&run->shop, &run->player, state->column, state->row);
    rg_ui_draw_clean_frame(desc_x, desc_y, desc_w, desc_h, rg_ui_color(RG_UI_COLOR_BORDER));
    if (cursor_skill != NULL) {
        if (state->column == RG_UI_SHOP_COLUMN_OFFERS && run->shop.config != NULL) {
            if (rg_skill_shop_is_frozen(&run->shop, state->row)) {
                riv_snprintf(buf, sizeof(buf), "%s - %dSP [F]", cursor_skill->display_name,
                             run->shop.config->shop_buy_cost);
            } else {
                riv_snprintf(buf, sizeof(buf), "%s - %d SP", cursor_skill->display_name,
                             run->shop.config->shop_buy_cost);
            }
        } else if (state->column == RG_UI_SHOP_COLUMN_BUILD && run->shop.config != NULL) {
            int sell_val = rg_skill_shop_sell_value(&run->shop, cursor_skill);
            riv_snprintf(buf, sizeof(buf), "%s (+%dSP)", cursor_skill->display_name, sell_val);
        } else {
            riv_snprintf(buf, sizeof(buf), "%s", cursor_skill->display_name);
        }
        rg_ui_copy_trunc(buf, (int)sizeof(buf), buf, tip_cols);
        rg_ui_draw_text_plain(buf, RG_UI_FONT_BODY, RIV_TOPLEFT, tip_x, desc_y + 3, 1,
                              rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
        riv_draw_rect_fill(tip_x, desc_y + 10, desc_w - 10, 1, RG_UI_PAL_BORDER);

        rg_ui_draw_skill_tooltip(cursor_skill, &run->player.stats, state->details, tip_x,
                                 desc_y + 12, tip_cols);

        rg_ui_draw_text_plain(
            state->details ? "SHIFT:CLOSE" : "SHIFT:DETAILS", RG_UI_FONT_BODY, RIV_TOPRIGHT,
            tip_right, desc_y + 41, 1,
            rg_ui_color(state->details ? RG_UI_COLOR_GOLD : RG_UI_COLOR_TEXT_DIM));
    } else {
        bool locked = (state->column == RG_UI_SHOP_COLUMN_OFFERS)
                          ? !rg_skill_shop_is_offer_slot_unlocked(&run->shop, state->row)
                          : !rg_player_is_slot_unlocked(&run->player, state->row);

        riv_draw_text(locked ? "SLOT LOCKED" : "SLOT EMPTY", RG_UI_FONT_BODY, RIV_TOPLEFT, tip_x,
                      desc_y + 3, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }

    {
        const rg_ui_key_hint_t hints[] = {
            {"ARROWS", "move", RG_UI_COLOR_GOLD},
            {"Z", state->holding ? "drop" : "pick",
             state->holding ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_GOLD},
            {"F", "freeze", RG_UI_COLOR_MP},
            {"C", "sell", RG_UI_COLOR_GOLD},
            {"X", "roll", RG_UI_COLOR_GOLD},
            {"ENTER", "fight", RG_UI_COLOR_HIGHLIGHT},
        };
        rg_ui_draw_footer_hints(hints, 6, 8);
    }
}

/* One slot in the gear sheet's equipment list. */
static void rg_ui_draw_gear_row(const rg_ui_shop_t *state, const rg_player_t *player, int slot,
                                int x, int y, int w, uint64_t frame) {
    const rg_armor_opt_t *opt = &player->equipment[slot];
    bool is_cursor = (state->gear_row == slot && !state->armor_modal);
    int lean = rg_ui_cursor_lean(state->move_frame, state->move_dir, frame);
    char line[48];

    if (is_cursor) {
        riv_draw_rect_fill(x, y - 2, w, RG_UI_SHOP_ROW_H - 1, rg_ui_color(RG_UI_COLOR_PANEL));
        riv_draw_rect_line(x, y - 2, w, RG_UI_SHOP_ROW_H - 1, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
        if (rg_ui_cursor_on(frame)) {
            rg_ui_draw_marker(x + 2 + lean, y);
        }
    }

    /* 16x16 slot icon: the gear art for the slot, or a dim placeholder box. */
    if (opt->present) {
        uint64_t sheet = rg_ui_equip_sheet();

        riv_draw_rect_line(x + 11, y - 3, 18, 18, rg_ui_armor_rarity_color(opt->item.level, true));
        if (sheet != 0) {
            riv_draw_sprite(rg_ui_armor_sprite_id(&opt->item), sheet, x + 12, y - 2, 1, 1, 1, 1);
        }
    } else {
        riv_draw_rect_line(x + 13, y - 1, 14, 14, rg_ui_color(RG_UI_COLOR_BORDER));
    }

    rg_ui_shop_format_equip(line, (int)sizeof(line), (rg_armor_slot_t)slot,
                            opt->present ? &opt->item : NULL);
    rg_ui_copy_trunc(line, (int)sizeof(line), line, (w - 34) / rg_ui_font_advance(RG_UI_FONT_BODY));
    riv_draw_text(line, RG_UI_FONT_BODY, RIV_TOPLEFT, x + 30, y + 3, 1,
                  opt->present ? (is_cursor ? rg_ui_color(RG_UI_COLOR_HIGHLIGHT)
                                            : rg_ui_armor_rarity_color(opt->item.level, false))
                               : rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}

/* The full stat block of the gear cursor's item (or a hint when empty). */
static void rg_ui_draw_gear_detail(const rg_player_t *player, int slot, int x, int y, int w) {
    const rg_armor_opt_t *opt = &player->equipment[slot];
    uint32_t rarity_text;
    char name[RG_ARMOR_NAME_MAX];
    char sub[32];
    int cols = (w - 8) / rg_ui_font_advance(RG_UI_FONT_BODY);
    int i;

    if (!opt->present) {
        riv_draw_text("EMPTY SLOT", RG_UI_FONT_BODY, RIV_CENTER, x + w / 2, y + 8, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        riv_draw_text("Nothing equipped", RG_UI_FONT_BODY, RIV_CENTER, x + w / 2, y + 20, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        return;
    }

    rarity_text = rg_ui_armor_rarity_color(opt->item.level, false);
    rg_ui_copy_trunc(name, (int)sizeof(name), opt->item.display_name, cols);
    riv_draw_text(name, RG_UI_FONT_BODY, RIV_CENTER, x + w / 2, y, 1, rarity_text);
    riv_snprintf(sub, sizeof(sub), "%s L%d %s", rg_armor_slot_name((rg_armor_slot_t)slot),
                 opt->item.level, rg_ui_armor_rarity_label(opt->item.level));
    rg_ui_copy_trunc(sub, (int)sizeof(sub), sub, cols);
    riv_draw_text(sub, RG_UI_FONT_BODY, RIV_CENTER, x + w / 2, y + 8, 1, rarity_text);

    for (i = 0; i < RG_UI_STAT_COUNT; i++) {
        rg_ui_stat_t stat = (rg_ui_stat_t)i;
        rg_ui_draw_stat_line(x + 5, y + 18 + i * 8, stat, rg_ui_armor_stat(&opt->item, stat));
    }
}

/*
 * The HERO & GEAR tab (y=22..124): Hero Summary (x=3, y=22, w=54, h=102),
 * middle EQUIPPED (x=60, y=22, w=88, h=102) with 6 slots at y=37+i*14, and
 * right DETAIL (x=151, y=22, w=86, h=102) with 8-stat detail.
 */
static void rg_ui_draw_shop_hero_gear(const rg_ui_shop_t *state, const rg_game_run_t *run,
                                      uint64_t frame) {
    const rg_player_t *player = &run->player;
    int i;

    rg_ui_draw_hero_summary(player, 3, 22, 54, 102);

    rg_ui_draw_clean_frame(60, 22, 88, 102, rg_ui_color(RG_UI_COLOR_BORDER));
    riv_draw_text("EQUIPPED", RG_UI_FONT_BODY, RIV_TOPLEFT, 65, 26, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_rect_fill(64, 34, 80, 1, RG_UI_PAL_BORDER);
    for (i = 0; i < RG_PLAYER_EQUIPMENT_SLOTS; i++) {
        rg_ui_draw_gear_row(state, player, i, 64, 37 + i * RG_UI_SHOP_ROW_H, 80, frame);
    }

    rg_ui_draw_clean_frame(151, 22, 86, 102, rg_ui_color(RG_UI_COLOR_BORDER));
    riv_draw_text("DETAIL", RG_UI_FONT_BODY, RIV_TOPLEFT, 156, 26, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_rect_fill(155, 34, 78, 1, RG_UI_PAL_BORDER);
    rg_ui_draw_gear_detail(player, state->gear_row, 151, 38, 86);

    {
        static const rg_ui_key_hint_t hints[] = {
            {"ARROWS", "select", RG_UI_COLOR_GOLD},
            {"Q/E", "tab", RG_UI_COLOR_GOLD},
            {"ENTER", "fight", RG_UI_COLOR_HIGHLIGHT},
        };
        rg_ui_draw_footer_hints(hints, 3, 12);
    }
}

void rg_ui_draw_shop(const rg_ui_shop_t *state, const rg_game_run_t *run, uint64_t frame) {
    rg_ui_draw_backdrop(RG_UI_SCREEN_SHOP);

    if (state->armor_modal) {
        rg_ui_draw_shop_armor_modal(state, run, frame);
        return;
    }

    rg_ui_draw_shop_header(state, run);
    rg_ui_draw_shop_tabs(state);

    if (state->page == RG_UI_SHOP_PAGE_HERO_GEAR) {
        rg_ui_draw_shop_hero_gear(state, run, frame);
    } else {
        rg_ui_draw_shop_skills(state, run, frame);
    }
}

#define RG_UI_BATTLE_COL_W 112
#define RG_UI_BATTLE_LOG_Y 104
#define RG_UI_BATTLE_LOG_LINE_H 6
#define RG_UI_BATTLE_LOG_LINES 3

/* A filled gauge with its label drawn on top. `chip` is the sliver of
 * recently lost ground the easing leaves behind; it is drawn first, in the
 * danger colour, so the fill uncovers it as it drains. `alert` blinks the
 * frame red, for a gauge that is close to empty. */
static void rg_ui_draw_battle_bar(int x, int y, int w, int h, rg_fx_t current, rg_fx_t maximum,
                                  rg_fx_t chip, rg_ui_color_t fill, bool alert, const char *label) {
    int filled = 0;
    int chipped = 0;

    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    if (maximum > 0) {
        filled = (int)((int64_t)w * current / maximum);
        chipped = (int)((int64_t)w * chip / maximum);
        if (filled < 0) {
            filled = 0;
        } else if (filled > w) {
            filled = w;
        }
        if (chipped < 0) {
            chipped = 0;
        } else if (chipped > w) {
            chipped = w;
        }
    }
    if (chipped > filled) {
        riv_draw_rect_fill(x, y, chipped, h, rg_ui_color(RG_UI_COLOR_DANGER));
    }
    if (filled > 0) {
        riv_draw_rect_fill(x, y, filled, h, rg_ui_color(fill));
    }
    riv_draw_rect_line(x, y, w, h, rg_ui_color(alert ? RG_UI_COLOR_DANGER : RG_UI_COLOR_BORDER));
    riv_draw_text(label, RG_UI_FONT_BODY, RIV_TOPLEFT, x + 3, y + 2, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT));
}

/* One rotation slot shown as a compact 16x16 skill icon with a cursor frame;
 * the slot that acts next is highlighted. */
static void rg_ui_draw_battle_skill_icon(const rg_skill_def_t *skill, int x, int y, bool is_next) {
    riv_draw_rect_fill(x - 1, y - 1, RG_UI_SKILL_ICON_SIZE + 2, RG_UI_SKILL_ICON_SIZE + 2,
                       rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(x - 1, y - 1, RG_UI_SKILL_ICON_SIZE + 2, RG_UI_SKILL_ICON_SIZE + 2,
                       rg_ui_color(is_next ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_BORDER));
    if (skill != NULL) {
        rg_ui_draw_skill_icon(skill, x, y);
    } else {
        riv_draw_rect_fill(x + RG_UI_SKILL_ICON_SIZE / 2 - 2, y + RG_UI_SKILL_ICON_SIZE / 2 - 2, 4,
                           4, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }
}

/* What the renderer shows for one combatant's gauges: the eased read-outs the
 * kernel ticks forward, plus whether a strike just landed in its niche. */
typedef struct {
    rg_fx_t hp;
    rg_fx_t mp;
    rg_fx_t chip_hp;
    bool hit;
} rg_ui_battle_gauge_t;

/* Frames a struck portrait keeps flashing and shaking for. */
#define RG_UI_BATTLE_HIT_FRAMES 5
/* Pixels the struck portrait is knocked sideways. */
#define RG_UI_BATTLE_HIT_SHAKE 1

/*
 * Draws a combatant's column: a 32x32 portrait with the name/level beside it,
 * the HP/MP gauges, the active status-effect chips, and the rotation as a
 * compact row of skill icons.
 *
 * `slide` offsets the whole column horizontally so the screen can slide it in
 * from its own edge on entry; `gauge` supplies the eased bar values rather than
 * the raw stats, which is what makes the gauges drain instead of jumping.
 */
static void rg_ui_draw_battle_side(int x, int y, bool right, const char *name, int level,
                                   const rg_stats_t *stats, const rg_ui_battle_gauge_t *gauge,
                                   const rg_skill_def_t *const *build, int unlocked, int next_index,
                                   rg_ui_color_t accent, const rg_status_t *status,
                                   bool low_mp_fatigue, bool is_boss, uint64_t sprite_sheet,
                                   int sprite_cell, int slide, uint64_t frame) {
    const int col_w = RG_UI_BATTLE_COL_W;
    int sprite_x = right ? x + col_w - 32 : x;
    int name_dx = right ? x + col_w - 34 : x + 34;
    riv_align name_align = right ? RIV_TOPRIGHT : RIV_TOPLEFT;
    char buf[48];
    int i;

    x += slide;
    sprite_x += slide;
    name_dx += slide;

    /*
     * 32x32 combatant portrait at the outer top corner, in an opaque niche.
     * The painted backdrops are busy and the portraits are mostly near-black,
     * so a solid recess behind them is what keeps the silhouette readable.
     *
     * A strike that just landed knocks the portrait a pixel and lays a dense
     * bone-coloured hatch over it for a few frames: one blit of the dither mask
     * reads as the portrait catching the light of the blow.
     */
    if (sprite_sheet != 0) {
        int shake = gauge->hit ? RG_UI_BATTLE_HIT_SHAKE : 0;

        /* Niche floor is the old flat backdrop colour: the theme portraits are
         * drawn for it, and it sits above the darkened art. */
        riv_draw_rect_fill(sprite_x - 1, y - 1, 34, 34, rg_ui_color(RG_UI_COLOR_BG));
        if (is_boss) {
            riv_draw_rect_line(sprite_x - 2, y - 2, 36, 36, rg_ui_color(RG_UI_COLOR_HP));
            riv_draw_rect_line(sprite_x - 1, y - 1, 34, 34,
                               rg_ui_color(gauge->hit ? RG_UI_COLOR_DANGER : RG_UI_COLOR_GOLD));
        } else {
            riv_draw_rect_line(sprite_x - 1, y - 1, 34, 34,
                               rg_ui_color(gauge->hit ? RG_UI_COLOR_DANGER : RG_UI_COLOR_BORDER));
        }
        riv_draw_sprite((uint32_t)sprite_cell, sprite_sheet, sprite_x + shake, y, 1, 1, 1, 1);
        if (gauge->hit) {
            rg_ui_draw_dither(RG_UI_DITHER_HIT, sprite_x, y, 32, 32);
        }
    }

    /* Name + level, on the inner side of the portrait. */
    if (is_boss) {
        riv_draw_text("BOSS", RG_UI_FONT_HEAD, name_align, name_dx, y, 1,
                      rg_ui_color(RG_UI_COLOR_GOLD));
        riv_draw_text(name, RG_UI_FONT_BODY, name_align, name_dx, y + 9, 1,
                      rg_ui_color(RG_UI_COLOR_GOLD));
        riv_draw_text(riv_tprintf("LV %d", level), RG_UI_FONT_BODY, name_align, name_dx, y + 17, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    } else {
        riv_draw_text(name, RG_UI_FONT_HEAD, name_align, name_dx, y, 1, rg_ui_color(accent));
        riv_draw_text(riv_tprintf("LV %d", level), RG_UI_FONT_BODY, name_align, name_dx, y + 9, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }

    /* HP/MP gauges below the portrait, ticking towards the real values. The HP
     * gauge blinks red while it is in the last quarter of the bar: a lethal
     * read is visible even to someone looking at the wrong column. */
    rg_ui_text_ratio(buf, (int)sizeof(buf), gauge->hp, stats->total_hp);
    rg_ui_draw_battle_bar(
        x, y + 34, col_w, 7, gauge->hp, stats->total_hp, gauge->chip_hp, RG_UI_COLOR_HP,
        stats->total_hp > 0 && gauge->hp * 4 < stats->total_hp && rg_fx_blink(frame, 6) != 0,
        riv_tprintf("HP %s", buf));
    rg_ui_text_ratio(buf, (int)sizeof(buf), gauge->mp, stats->total_mp);
    rg_ui_draw_battle_bar(x, y + 42, col_w, 7, gauge->mp, stats->total_mp, 0, RG_UI_COLOR_MP,
                          stats->total_mp > 0 && gauge->mp * 4 < stats->total_mp &&
                              rg_fx_blink(frame, 6) != 0,
                          riv_tprintf("MP %s", buf));
    if (low_mp_fatigue) {
        riv_draw_text("FTG", RG_UI_FONT_BODY, RIV_TOPRIGHT, x + col_w - 2, y + 43, 1,
                      rg_ui_color(RG_UI_COLOR_DANGER));
    }

    /* Active status effects: [8x8 icon][value] chips. */
    rg_ui_draw_status_row(status, x, y + 51);

    /* Rotation as a compact row of skill icons; the next-to-act is highlighted. */
    riv_draw_text("ROTATION", RG_UI_FONT_BODY, RIV_TOPLEFT, x, y + 62, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    for (i = 0; i < RG_PLAYER_BUILD_SLOTS; i++) {
        const rg_skill_def_t *skill = (i < unlocked) ? build[i] : NULL;
        rg_ui_draw_battle_skill_icon(skill, x + i * (RG_UI_SKILL_ICON_SIZE + 2), y + 68,
                                     i < unlocked && i == next_index);
    }
}

/* Frames the per-hit log takes to slide up after a turn lands. */
#define RG_UI_BATTLE_LOG_SLIDE_FRAMES 6
/* Pixels the log starts below its resting place. */
#define RG_UI_BATTLE_LOG_SLIDE 6

/* Per-hit read-out of the last resolved turn: one line per damage event, most
 * recent last. Nothing is drawn until a turn has resolved; when a turn does
 * resolve, the whole band slides up so the new read-out announces itself. */
static void rg_ui_draw_battle_log(const rg_turn_result_t *result, bool has_result,
                                  uint64_t result_frame, uint64_t frame) {
    char buf[48];
    int shown;
    int first;
    int ly;
    int i;

    if (!has_result) {
        return;
    }
    ly = RG_UI_BATTLE_LOG_Y + rg_fx_ease_out(result_frame, frame, RG_UI_BATTLE_LOG_SLIDE_FRAMES,
                                             RG_UI_BATTLE_LOG_SLIDE, 0);

    if (result->damage_event_count <= 0) {
        riv_draw_text("NO DAMAGE THIS TURN", RG_UI_FONT_BODY, RIV_TOPLEFT, 4, ly, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
        return;
    }

    shown = result->damage_event_count;
    if (shown > RG_UI_BATTLE_LOG_LINES) {
        shown = RG_UI_BATTLE_LOG_LINES;
    }
    first = result->damage_event_count - shown;
    for (i = 0; i < shown; i++) {
        const rg_damage_event_t *event = &result->damage_events[first + i];
        bool on_enemy = strcmp(event->target, "enemy") == 0;

        rg_ui_battle_format_event(buf, (int)sizeof(buf), event);
        riv_draw_text(buf, RG_UI_FONT_BODY, RIV_TOPLEFT, 4, ly, 1,
                      rg_ui_color(on_enemy ? RG_UI_COLOR_HP : RG_UI_COLOR_DANGER));
        ly += RG_UI_BATTLE_LOG_LINE_H;
    }
}

/*
 * Rising damage numbers over the niche that took the hit. Each one is a pure
 * function of its own start stamp: it climbs 12px across its life and blinks
 * out over the last third, so nothing needs clearing and two turns' numbers
 * can overlap without either one wedging.
 */
#define RG_UI_BATTLE_FLOAT_RISE 12
#define RG_UI_BATTLE_FLOAT_FADE 8
/* Niche origins the numbers rise from, and the per-lane stagger between two
 * hits that land in the same turn. Matches the portrait niches at x=4 / x=204. */
#define RG_UI_BATTLE_FLOAT_X_PLAYER 6
#define RG_UI_BATTLE_FLOAT_X_ENEMY 206
#define RG_UI_BATTLE_FLOAT_LANE_DX 7
#define RG_UI_BATTLE_FLOAT_Y 30

static void rg_ui_draw_battle_floats(const rg_ui_battle_t *state, uint64_t frame) {
    char buf[16];
    int i;

    for (i = 0; i < RG_UI_BATTLE_FLOATS; i++) {
        const rg_ui_battle_float_t *fl = &state->floats[i];
        uint64_t elapsed;
        int x;
        int y;

        if (!fl->active) {
            continue;
        }
        elapsed = rg_fx_elapsed(fl->start, frame);
        if (elapsed + RG_UI_BATTLE_FLOAT_FADE >= RG_UI_BATTLE_FLOAT_FRAMES &&
            rg_fx_blink(frame, 2) == 0) {
            continue;
        }
        x = (fl->on_enemy ? RG_UI_BATTLE_FLOAT_X_ENEMY : RG_UI_BATTLE_FLOAT_X_PLAYER) +
            fl->lane * RG_UI_BATTLE_FLOAT_LANE_DX;
        y = RG_UI_BATTLE_FLOAT_Y +
            rg_fx_ramp(fl->start, frame, RG_UI_BATTLE_FLOAT_FRAMES, 0, -RG_UI_BATTLE_FLOAT_RISE);
        rg_ui_text_fx(buf, (int)sizeof(buf), fl->amount, 0);
        if (fl->is_fatigue) {
            riv_draw_text(riv_tprintf("-%s FTG", buf), RG_UI_FONT_BODY, RIV_TOPLEFT, x, y, 1,
                          rg_ui_color(RG_UI_COLOR_DANGER));
        } else if (fl->is_crit) {
            riv_draw_text(riv_tprintf("%s!", buf), RG_UI_FONT_BODY, RIV_TOPLEFT, x, y, 1,
                          rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
        } else {
            riv_draw_text(buf, RG_UI_FONT_BODY, RIV_TOPLEFT, x, y, 1,
                          rg_ui_color(fl->on_enemy ? RG_UI_COLOR_HP : RG_UI_COLOR_GOLD));
        }
    }
}

/* enemies32.png theme rows pick one distinct foe per engine sprite variant. */
static const int rg_ui_enemy_cell_by_sprite[3] = {4, 0, 8}; /* skeleton, wolf, bandit */

/* Frames the combat columns take to slide in from their own edge on entry. */
#define RG_UI_BATTLE_ENTER_FRAMES 10
/* Pixels each column starts outboard of its resting place. */
#define RG_UI_BATTLE_ENTER_SLIDE 8
/* Frames a resolved turn hazes the whole screen, and how much damage is
 * needed before the impact is worth showing at all. */
#define RG_UI_BATTLE_IMPACT_FRAMES 2

void rg_ui_draw_battle(const rg_ui_battle_t *state, const rg_game_run_t *run,
                       const rg_battle_t *battle, uint64_t frame) {
    int p_next = 0;
    int e_next = 0;
    int p_total = 0;
    int e_total = 0;
    int e_sprite = 0;
    const rg_status_t *p_status = NULL;
    const rg_status_t *e_status = NULL;
    bool over = state->overlay_open || (battle != NULL && rg_battle_is_over(battle));
    rg_ui_battle_gauge_t p_gauge;
    rg_ui_battle_gauge_t e_gauge;
    int p_slide;
    int e_slide;
    int i;
    bool damaged = false;

    bool p_fatigue = false;
    bool e_fatigue = false;

    rg_ui_draw_backdrop(RG_UI_SCREEN_BATTLE);

    if (battle != NULL) {
        const rg_skill_def_t *p_skill = rg_battle_player_next_skill(battle);
        const rg_skill_def_t *e_skill = rg_battle_enemy_next_skill(battle);

        p_total = rg_battle_player_rotation_size(battle);
        e_total = rg_battle_enemy_rotation_size(battle);
        p_next = rg_battle_player_next_slot_index(battle);
        e_next = rg_battle_enemy_next_slot_index(battle);
        p_status = &battle->player_status;
        e_status = &battle->enemy_status;
        p_fatigue = (run->player.stats.mp <= 0) ||
                    (p_skill != NULL && rg_fx_from_double(p_skill->mp_cost) > run->player.stats.mp);
        e_fatigue = (run->enemy.stats.mp <= 0) ||
                    (e_skill != NULL && rg_fx_from_double(e_skill->mp_cost) > run->enemy.stats.mp);
    }

    e_sprite = run->enemy.sprite;
    if (e_sprite < 0 || e_sprite > 2) {
        e_sprite = 0;
    }

    /* Both columns slide in from their own edge when the screen becomes active. */
    p_slide = rg_fx_ease_out(state->enter_frame, frame, RG_UI_BATTLE_ENTER_FRAMES,
                             -RG_UI_BATTLE_ENTER_SLIDE, 0);
    e_slide = rg_fx_ease_out(state->enter_frame, frame, RG_UI_BATTLE_ENTER_FRAMES,
                             RG_UI_BATTLE_ENTER_SLIDE, 0);

    /*
     * The gauges show the eased read-outs rather than the live stats, and each
     * side flashes while one of its own numbers is still rising: the flash and
     * the float are two views of the same stamped turn, so they always agree.
     */
    p_gauge.hp = state->shown_player_hp;
    p_gauge.mp = state->shown_player_mp;
    p_gauge.chip_hp = state->chip_player_hp;
    p_gauge.hit = false;
    e_gauge.hp = state->shown_enemy_hp;
    e_gauge.mp = state->shown_enemy_mp;
    e_gauge.chip_hp = state->chip_enemy_hp;
    e_gauge.hit = false;
    for (i = 0; i < RG_UI_BATTLE_FLOATS; i++) {
        const rg_ui_battle_float_t *fl = &state->floats[i];

        if (!fl->active || !rg_fx_running(fl->start, frame, RG_UI_BATTLE_HIT_FRAMES)) {
            continue;
        }
        if (fl->on_enemy) {
            e_gauge.hit = true;
        } else {
            p_gauge.hit = true;
        }
        if (fl->amount > 0) {
            damaged = true;
        }
    }

    const char *enemy_name = (run->enemy.title[0] != '\0') ? run->enemy.title : "ENEMY";
    rg_ui_draw_battle_side(4, 4, false, run->player.character_class_name, run->player.level,
                           &run->player.stats, &p_gauge, run->player.build, p_total, p_next,
                           RG_UI_COLOR_GOLD, p_status, p_fatigue, false, rg_ui_char_sheet(), 0,
                           p_slide, frame);
    rg_ui_draw_battle_side(124, 4, true, enemy_name, run->enemy.level, &run->enemy.stats, &e_gauge,
                           run->enemy.build, e_total, e_next,
                           run->enemy.is_boss ? RG_UI_COLOR_GOLD : RG_UI_COLOR_DANGER, e_status,
                           e_fatigue, run->enemy.is_boss, rg_ui_enemy_sheet(),
                           rg_ui_enemy_cell_by_sprite[e_sprite], e_slide, frame);

    /* Vertical divider: stops above the per-hit log band. */
    riv_draw_rect_fill(119, 2, 1, RG_UI_BATTLE_LOG_Y - 4, rg_ui_color(RG_UI_COLOR_BORDER));

    /* Per-hit read-out of the last resolved turn, sliding in on resolution. */
    rg_ui_draw_battle_log(&state->last_result, state->has_result, state->result_frame, frame);

    /* Damage numbers over the niches that took the hit. */
    rg_ui_draw_battle_floats(state, frame);

    /*
     * One frame of half-tone light over the whole scene when a turn actually
     * drew blood: the hit the gauges and the niches are reacting to, at the
     * screen's own level. Deliberately one blit and one frame.
     */
    if (damaged && rg_fx_running(state->result_frame, frame, RG_UI_BATTLE_IMPACT_FRAMES)) {
        rg_ui_draw_dither(RG_UI_DITHER_IMPACT, 0, 0, RG_UI_SCREEN_WIDTH, RG_UI_SCREEN_HEIGHT);
    }

    if (over) {
        const char *title =
            (battle != NULL && battle->outcome == RG_BATTLE_PLAYER_WON) ? "VICTORY" : "DEFEAT";
        rg_ui_color_t title_color = (battle != NULL && battle->outcome == RG_BATTLE_PLAYER_WON)
                                        ? RG_UI_COLOR_HP
                                        : RG_UI_COLOR_DANGER;
        int py = RG_UI_SCREEN_HEIGHT / 2 - 26;
        /* The outcome panel grows out of nothing, so it reads as the run
         * stopping rather than as a card that was always there. */
        int panel_h = rg_fx_ease_out(state->result_frame, frame, 8, 0, 52);
        int panel_y = py + (52 - panel_h) / 2;

        rg_ui_draw_frame9_trim2(40, panel_y, 160, panel_h);
        riv_draw_text(title, RG_UI_FONT_HEAD, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, py + 10, 2,
                      rg_ui_color(title_color));
        riv_draw_text(
            riv_tprintf("WINS %d/%d   LIVES %d", run->rounds_won, run->target_wins, run->lives),
            RG_UI_FONT_BODY, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, py + 30, 1,
            rg_ui_color(RG_UI_COLOR_TEXT));
        riv_draw_text("ENTER: CONTINUE", RG_UI_FONT_BODY, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                      py + 40, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    } else {
        riv_draw_text(
            riv_tprintf("TURN %d   ENTER: NEXT TURN", battle != NULL ? battle->turn_number + 1 : 1),
            RG_UI_FONT_BODY, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, RG_UI_SCREEN_HEIGHT - 6, 1,
            rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }
}

/* Draws one "+= value label" line when the bonus is positive, returning the
 * next baseline y, in the stat's canonical colour. */
static int rg_ui_draw_class_bonus(int x, int y, rg_ui_stat_t stat, double value) {
    if (value <= 0.0) {
        return y;
    }
    rg_ui_draw_stat_line(x, y, stat, rg_fx_from_double(value));
    return y + 8;
}

/* Frames the draft cards take to slide in from the right when the screen
 * becomes active, and the flash a picked card gets as the choice lands. */
#define RG_UI_DRAFT_SLIDE_FRAMES 8
#define RG_UI_DRAFT_SLIDE 10
#define RG_UI_DRAFT_CONFIRM_FRAMES 6

static void rg_ui_draw_class_card(const rg_ui_class_draft_t *state, const rg_game_run_t *run,
                                  int index, int x, int y, int w, int h, int slide,
                                  uint64_t frame) {
    const rg_class_def_t *cls;
    rg_stat_bonus_t bonus;
    bool selected = (index == state->selected);
    bool picked =
        selected && rg_fx_running(state->confirm_frame, frame, RG_UI_DRAFT_CONFIRM_FRAMES);
    int class_id;
    int inner_x;
    int ly;
    int casts;

    if (index >= state->choice_count) {
        return;
    }
    x += slide;
    class_id = state->choice_ids[index];
    cls = run->database != NULL ? rg_database_get_class(run->database, class_id) : NULL;
    if (cls == NULL) {
        return;
    }

    /* The card the choice lands on lights up gold for a few frames, so the
     * confirmation reads on the card itself and not only in the screen change. */
    if (picked) {
        riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_GOLD));
    }
    riv_draw_rect_fill(x, y, w, h, rg_ui_color(RG_UI_COLOR_PANEL));
    riv_draw_rect_line(x, y, w, h,
                       rg_ui_color(selected ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_BORDER));
    /* The selected card's inner frame blinks, so focus survives the blink of a
     * label or a colour-blind reader. */
    if (selected && (picked || rg_ui_cursor_on(frame))) {
        riv_draw_rect_line(x + 1, y + 1, w - 2, h - 2, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    }

    inner_x = x + 5;
    riv_draw_text(cls->display_name, RG_UI_FONT_HEAD, RIV_CENTER, x + w / 2, y + 6, 1,
                  rg_ui_color(picked ? RG_UI_COLOR_GOLD
                                     : (selected ? RG_UI_COLOR_HIGHLIGHT : RG_UI_COLOR_GOLD)));

    bonus = rg_class_get_bonus_stats(class_id);
    ly = y + 20;
    ly = rg_ui_draw_class_bonus(inner_x, ly, RG_UI_STAT_HP, bonus.hp);
    ly = rg_ui_draw_class_bonus(inner_x, ly, RG_UI_STAT_MP, bonus.mp);
    ly = rg_ui_draw_class_bonus(inner_x, ly, RG_UI_STAT_ATK, bonus.physical_power);
    ly = rg_ui_draw_class_bonus(inner_x, ly, RG_UI_STAT_MAG, bonus.magic_power);
    ly = rg_ui_draw_class_bonus(inner_x, ly, RG_UI_STAT_DEF, bonus.armor);
    ly = rg_ui_draw_class_bonus(inner_x, ly, RG_UI_STAT_RES, bonus.magic_resistance);
    ly = rg_ui_draw_class_bonus(inner_x, ly, RG_UI_STAT_SPD, bonus.speed);
    rg_ui_draw_class_bonus(inner_x, ly, RG_UI_STAT_CRIT, bonus.critical_chance);

    riv_draw_text("+20% EFFICACY", RG_UI_FONT_BODY, RIV_TOPLEFT, inner_x, y + h - 18, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));

    casts = rg_game_run_class_cast_count(run, class_id);
    if (casts > 0) {
        riv_draw_text(riv_tprintf("USED %dx", casts), RG_UI_FONT_BODY, RIV_TOPLEFT, inner_x,
                      y + h - 9, 1, rg_ui_color(RG_UI_COLOR_HIGHLIGHT));
    } else {
        riv_draw_text("UNUSED", RG_UI_FONT_BODY, RIV_TOPLEFT, inner_x, y + h - 9, 1,
                      rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }
}

void rg_ui_draw_class_draft(const rg_ui_class_draft_t *state, const rg_game_run_t *run,
                            uint64_t frame) {
    bool first = (run->player.active_class_count == 0);
    /* Cards slide in from the right when the screen becomes active. */
    int slide =
        rg_fx_ease_out(state->enter_frame, frame, RG_UI_DRAFT_SLIDE_FRAMES, RG_UI_DRAFT_SLIDE, 0);
    int i;

    rg_ui_draw_backdrop(RG_UI_SCREEN_CLASS_DRAFT);

    riv_draw_text(first ? "CHOOSE YOUR CLASS" : "CHOOSE YOUR SPECIALIZATION", RG_UI_FONT_HEAD,
                  RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 5, 1, rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_text(first ? "Channel a vocation to survive the wilds."
                        : "Add a secondary archetype for hybrid synergy.",
                  RG_UI_FONT_BODY, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 16, 1,
                  rg_ui_color(RG_UI_COLOR_TEXT_DIM));

    for (i = 0; i < RG_UI_CLASS_DRAFT_MAX; i++) {
        rg_ui_draw_class_card(state, run, i, 8 + i * 77, 24, 70, 100, slide, frame);
    }

    riv_draw_text("ARROWS choose   ENTER pick", RG_UI_FONT_BODY, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                  RG_UI_SCREEN_HEIGHT - 6, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
}

void rg_ui_draw_game_over(const rg_game_run_t *run, uint64_t frame) {
    bool completed = rg_game_run_is_completed(run);
    /* The verdict drifts a pixel on a slow breath and the way out blinks, so a
     * screen with no input to react to is still not frozen. */
    int breath = rg_fx_breath(frame, 1, 45);

    rg_ui_draw_backdrop(RG_UI_SCREEN_GAME_OVER);

    riv_draw_text(completed ? "RUN COMPLETE" : "GAME OVER", RG_UI_FONT_HEAD, RIV_CENTER,
                  RG_UI_SCREEN_WIDTH / 2, 44 + breath, 3,
                  rg_ui_color(completed ? RG_UI_COLOR_HP : RG_UI_COLOR_DANGER));

    riv_draw_text(riv_tprintf("VICTORIES %d/%d", run->rounds_won, run->target_wins),
                  RG_UI_FONT_HEAD, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2, 78, 1,
                  rg_ui_color(RG_UI_COLOR_GOLD));
    riv_draw_text(riv_tprintf("LIVES REMAINING %d", run->lives), RG_UI_FONT_BODY, RIV_CENTER,
                  RG_UI_SCREEN_WIDTH / 2, 92, 1, rg_ui_color(RG_UI_COLOR_TEXT));

    if (rg_fx_blink(frame, RG_UI_MENU_BLINK_FRAMES) != 0) {
        riv_draw_text("ENTER: MAIN MENU", RG_UI_FONT_BODY, RIV_CENTER, RG_UI_SCREEN_WIDTH / 2,
                      RG_UI_SCREEN_HEIGHT - 12, 1, rg_ui_color(RG_UI_COLOR_TEXT_DIM));
    }
}
