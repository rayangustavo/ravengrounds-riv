# Art Manifest — `assets/art/*.png`

Sprite sheets generated for the RIV port (240×136). All PNGs are RGBA with a
clean transparent background.

## Palette & colour contract

The game runs on a **custom dark-fantasy palette**, not the libriv defaults.
Single source of truth: `tools/rg_palette.py` → `tools/make_palette.py` writes
`assets/art/palette.png`, and `src/riv/main.c` loads it with
`riv_load_palette("palette.png", 2)`, replacing indices 2..31 before any image
is created.

| index | meaning |
|-------|---------|
| 0 | sprite **colour key** (libriv default black). Every `riv_make_image` passes `color_key 0`: alpha=0 pixels are stored as index 0 and skipped when drawing. **Art must never contain opaque pure black.** |
| 1 | **font channel** (libriv default white). `riv_draw_text` swaps palette entry 1 for the requested colour, so glyph pixels must be pure white. |
| 2..31 | the 30-colour RAVENGROUNDS ramp (shadows, stone, bone, ember, blood, moss, arcane). |

Authored PNGs are snapped **offline** by `tools/quantize.py`
(`--write`; idempotent): alpha < 128 → transparent, alpha ≥ 128 → opaque, and
opaque pixels land exactly on a palette colour (opaque black snaps to
shadow1 `#14101c`). That makes the runtime's nearest-colour pass an exact
match. `rg_ui_draw.c` maps the UI colour roles onto specific indices via the
`RG_UI_PAL_*` defines.

Brighter or darker *versions* of an already-quantised image come from
`tools/darken.py`, which walks each pixel one ramp step at a time
(`--steps 2` for a backdrop, `--steps -2` to lift a subject off one). Because
the tool moves along the palette's own ramps, the result is still exact — no
second quantisation pass is needed.

> Byte order: libriv keeps palette values with red in the low byte, so a
> standard `#RRGGBB` written into the PNG's PLTE chunk round-trips to the
> same RGB on screen. The `RIV_RGB_*` constants in `riv_types` follow the same
> order, which is why their names match the *displayed* colour (e.g. `GOLD`
> shows as `#ECAB11`) even though reading them as `0xRRGGBB` suggests
> otherwise.

### Stat colours

Every combat stat reads in one colour wherever it is shown — the shop
character sheet, the reward modal, the gear detail, the class draft. The
reference is the original's `StatPresentation`
(`src/ui/common/stat_presentation.gd` in the Godot project), which paints HP
lime green, MP mana blue, ATK amber orange, MAG arcane violet, DEF warm gold,
RES coral rose, SPD sky cyan and CRIT crimson.

Those hexes are not in the ramp, so `RG_UI_PAL_STAT_*` in `rg_ui_draw.c` snap
each to its nearest ramp colour:

| stat  | reference | ramp            | stat  | reference | ramp            |
| ----- | --------- | --------------- | ----- | --------- | --------------- |
| HP    | `#47f641` | moss3 `#7fae3a` | RES   | `#f78d8d` | blood5 `#ff6b5a` |
| MP    | `#3898ec` | arcane3 `#5a78c0` | SPD | `#2890dc` | arcane3 `#5a78c0` |
| ATK   | `#ef6e10` | ember3 `#c08a2e` | CRIT | `#e74c3c` | blood4 `#d43a3a` |
| MAG   | `#bf55ec` | arcane4 `#8a5ad0` | DEF | `#e0b329` | ember4 `#e6b450` |

MP and SPD share arcane3: the reference paints them as near-identical azures
and the ramp holds no second readable blue. Like the original, these are
*text* colours only — the HP/MP gauges keep the battle HUD's crimson/blue.

### Skill tooltip colours

The shop's skill tooltip states a skill the way the original's InspectWindow
does (`StatPresentation.format_skill_body`): what it deals with the current
build, what scales it, what it inflicts — the role-playing description is
replaced by the numbers, as the brief asks. The band it lives in is narrower
than the old full-width panel (the hero's sheet grew tall beside it), so the
runs *wrap*: a scaling formula that needs two rows takes them, and each
effect badge gets a line of its own rather than sharing one with a
truncated "Effects:" prefix. The damage line and its type word use the
*damage-type* colour, which is the stat colour of the power the skill draws
from: physical reads in ATK ember3, magic in MAG arcane4.

Each effect keeps the original's per-type hue, snapped to the ramp:

| effect      | reference | ramp                     |
| ----------- | --------- | ------------------------ |
| shield      | `#3498db` | arcane3 (MP stat colour) |
| burn        | `#e67e22` | ember3 (ATK stat colour) |
| poison      | `#2ecc71` | moss3 (HP stat colour)   |
| bleed       | `#e74c3c` | blood4 (CRIT colour)     |
| vulnerable  | `#9b59b6` | arcane4 (MAG colour)     |
| weak        | `#95a5a6` | stone5 `RG_UI_PAL_WEAK`  |

`weak` is the only effect with no stat-colour landing: the reference paints it
a neutral grey and the ramp's stone5 is its nearest readable step. Held SHIFT
swaps the scaling badges for the formula (`100% ATK +10.0`) in the same ATK/MAG
colours, mirroring the reference's own SHIFT toggle.

Cell indices are **0-based**. To map a cell to its sheet pixel rectangle use
`x = col * cell`, `y = row * cell`.

## Backgrounds — `bg_*.png`, one per screen

Each full-screen 240×136 scene is drawn first, directly under the screen's
interface. They are opaque (no colour key in play), palette-exact, and pushed
two ramp steps down by `tools/darken.py` so the UI drawn over them keeps its
contrast.

| file | screen (enum order) | load |
|------|---------------------|------|
| `bg_menu.png` | MENU | `RG_UI_SCREEN_MENU` |
| `bg_race.png` | RACE_SELECT | `RG_UI_SCREEN_RACE_SELECT` |
| `bg_shop.png` | SHOP | `RG_UI_SCREEN_SHOP` |
| `bg_battle.png` | BATTLE | `RG_UI_SCREEN_BATTLE` |
| `bg_draft.png` | CLASS_DRAFT | `RG_UI_SCREEN_CLASS_DRAFT` |
| `bg_over.png` | GAME_OVER | `RG_UI_SCREEN_GAME_OVER` |

The array `RG_UI_BACKDROP_FILES` in `rg_ui_draw.c` is the join between the
screen enum and these filenames: lazy load, cached, and a *missing* file falls
back to a flat `riv_clear` (never aborts the frame — same rule as the sheets).

Two folk rules follow from the art being a painting:

* Text over it carries a 1–2px drop shadow. This is applied once, in the
  `rg_ui_text_shadowed` wrapper that the whole renderer aliases as
  `riv_draw_text`; a screen never draws its own shadow.
* Near-black subjects need an **opaque niche**. The combat portraits are the
  only sprites that sit straight on a painting, so `rg_ui_draw_battle_side`
  fills a 32×32 recess with the flat `RG_UI_COLOR_BG` first.

## status8.png — 64×16, 8×2 cells of 8×8  (status effects / "traits")

Highest-impact sheet: the battle HUD shows an active effect as `[8×8 icon][value]`.

| idx | effect | idx | effect |
|-----|------------|-----|------------|
| 0,0 | poison     | 0,4 | weak       |
| 1,0 | bleed      | 1,4 | vulnerable |
| 2,0 | burn       | 2,4 | slow       |
| 3,0 | shield     | 3,4 | stun       |
| 0,1 | regen      | 0,5 | speed+     |
| 1,1 | taunt      | 1,5 | armor+     |
| 2,1 | immune     | 2,5 | resist+    |
| 3,1 | crit+      | 3,5 | silence    |

Order in the file (col-major within the table above): cell index `i` (0..15)
lays out left-to-right, top row first: `poison bleed burn shield weak
vulnerable slow stun` (row 0), `regen taunt immune speed armor resist crit
silence` (row 1). Index = `rg_status_effect` id where possible.

## equipment16.png — 128×16, 8×1 cells of 16×16  (gear slots)

| idx | slot    | idx | slot   |
|-----|---------|-----|--------|
| 0   | helmet  | 4   | weapon1 (sword) |
| 1   | chest   | 5   | weapon2 (staff) |
| 2   | legs    | 6   | amulet |
| 3   | boots   | 7   | shield |

Rarity variants are NOT baked in — tint at render time (common=base,
rare=blue-ish, epic=purple/gold) to keep the sheet small.

## characters32.png — 256×128, 8×4 cells of 32×32  (the player)

**Cell 0 only.** The renderer blits cell 0 as the player's battle portrait
(`rg_ui_draw_battle_side`), and it is the new dark-fantasy hero, lifted two
ramp steps by `tools/darken.py --steps -2` so it reads against the
backdrops. The remaining cells are the untouched legacy generation: never
referenced, kept so nothing is destroyed. Re-cut them (or the hero's other
poses) only with a plan for which cell the renderer picks up next.

## enemies32.png — 128×128, 4×4 cells of 32×32  (foes, side view east)

| row | theme      | cells (left→right)                    |
|-----|------------|---------------------------------------|
| 0   | beasts     | wolf, bear, boar, spider              |
| 1   | undead     | skeleton, zombie, ghost, ghoul        |
| 2   | humanoids  | bandit, cultist, dark knight, assassin|
| 3 | monsters   | slime, fire elemental, golem, wraith  |

Index = `row * 4 + col`.

## skills16.png — 128×32, 8×2 cells of 16×16  (skill icons)

Pre-existing, derived from the Godot `skills32.png`. Mapped by the skill's
`art16_x` / `art16_y` columns in `skills.csv` (cell index = coords / 16).

## ui8.png — 64×32, 8×4 cells of 8×8  (UI tiles)

Trim-only tiles on a transparent background: draw a solid panel rect first,
then overlay the 9-slice trim. Cell index = `row * 8 + col`.

| idx | tile | idx | tile |
|-----|------------|-----|------------|
| 0  | frame TL   | 16 | bar bg (dark) |
| 1  | frame TR   | 17 | bar fill green |
| 2  | frame BL   | 18 | bar fill red   |
| 3  | frame BR   | 19 | bar fill blue  |
| 4  | edge top   | 20 | divider vertical (gold) |
| 5  | edge bottom| 21 | divider horizontal (gold) |
| 6  | edge left  | 22 | bullet diamond |
| 7  | edge right | 23 | sparkle |
| 8  | cursor ">" | 24 | skull ornament |
| 9  | cursor "v" | 25 | raven ornament |
| 10 | cursor "^" | 26 | gem |
| 11 | cursor "<" | 27 | plus cross |
| 12 | select fill (checker) | 28 | fill dark |
| 13 | dot         | 29 | fill darker |
| 14 | checkmark   | 30 | fill gold |
| 15 | X cross     | 31 | (blank/reserved) |

The 9-slice frame (idx 0–7) is drawn by `rg_ui_draw_frame9()`: panel fill first,
then tiled corner/edge tiles. Because the tiles are a full 8×8, the trim
occupies the panel's outer 8px — a `frame9` panel needs its content inset by at
least 8px, so only the large modals use it. Cursors/bars/ornaments can be
blitted directly with `riv_draw_sprite`.

## dither.png & dither_hit.png — 240×136 half-tone masks

Not sprites: **overlays**. libriv has no blending, so a flash is painted as a
half-tone of light rather than as a translucent rect. Index 0 in the mask is the
colour key, so unlit pixels show the scene through and a single
`riv_draw_image_rect` lays the haze over anything.

| file | colour | period | used for |
| ---- | ------ | ------ | -------- |
| `dither.png` | 19 ember5 | 4 (25%) | one-frame full-screen impact after a turn draws blood |
| `dither_hit.png` | 14 bone4 | 2 (50%) | a portrait that was just struck, over its 32×32 niche |

A pixel is lit when `(x + y) % period == 0`, i.e. a diagonal hatch — period 4
reads as an engraving, period 2 as a solid flash. The pattern is a pure function
of `(x, y)` with no randomness, so the assets regenerate byte-identically and
`tools/make_dither.py` alone audits them:

    python3 tools/make_dither.py                     # both shipped masks
    python3 tools/make_dither.py out.png --index 19 --period 2

## palette.png — 256-entry PLTE, one row

Not art: the palette is data. `tools/rg_palette.py` holds the 30 RGB triples and
`tools/make_palette.py` writes them into a PNG's PLTE chunk, which is all
`riv_load_palette` reads. Regenerate it from `tools/rg_palette.py` whenever a
colour changes — nothing else should carry the values.

## Verifying art

The sprite work cannot be inspected in isolation, so it is checked on the
emulator:

    rivemu -no-window -cartridge=ravengrounds.sqfs -stop-frame=N \
           -save-screenshot=shot.png

then read as text — `tools/screenshot_ascii.py` (block map with a palette
legend) or `tools/preview_luma.py` (grey ramp, for judging composition and
contrast without eyes on the image).

## Not yet generated (optional polish)

- `equipment32.png` — 32×32 gear preview for cards. Only needed for a large
  preview screen; the gear page uses `equipment16.png`.
- A 2px-trim frame sheet — `ui8.png`'s 8×8 tiles are too chunky for the small
  list panels, so they still use a plain rect + 1px border.
