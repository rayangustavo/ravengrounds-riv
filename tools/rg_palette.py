"""RAVENGROUNDS dark-fantasy palette — the single source of truth.

Consumed by ``make_palette.py`` (builds ``assets/art/palette.png``, the PNG
whose PLTE chunk ``riv_load_palette`` reads) and ``quantize.py`` (snaps
authored art to these colours offline so the runtime's nearest-colour pass
hits exact palette indices).

Colour conventions (verified against libriv at the pinned commit):

* libriv stores palette entries with **red in the low byte** (``0x00BBGGRR``):
  ``riv_load_palette`` builds ``blue<<16 | green<<8 | red`` from the PNG's
  PLTE bytes, the screenshot encoder reads it back the same way, and image
  quantisation compares pixel uint32s in the same order. So a standard
  ``#RRGGBB`` triple written into the PLTE round-trips to the same RGB on
  screen. (The ``RIV_RGB_*`` constants of ``riv_types.nelua`` are stored in
  that same low-red order: their names match the *displayed* colour — GOLD
  displays as #ECAB11. Reading the constants as 0xRRGGBB is the classic
  mistake; that is why AGENTS.md claims "GOLD is a blue".)
* ``riv_load_palette(filename, start_col)`` **skips** any colour already
  present in the active palette (the libriv defaults at 0..31 plus the
  zero-filled remainder), silently shifting every later index. Every custom
  colour below must therefore differ from all 32 default colours *as
  displayed* (``bswap(constant)``); :func:`check` enforces this, along with
  uniqueness within our own ramp.
* Index 0 (black) and index 1 (white) stay libriv defaults:
  - index 0 doubles as the sprites' colour key: ``riv_make_image(png, 0)``
    stores alpha=0 pixels as index 0 and drawing skips that index. Authored
    art must never use *opaque* pure black — ``quantize.py`` snaps it to
    shadow1 (#14101c).
  - index 1 is the font colour channel: ``riv_draw_text`` enables the swap
    palette with ``pal[1] = requested colour``, so glyph pixels must be pure
    white to quantise to the (still present) default white.
* The custom 30 colours load at ``start_col=2`` and fill indices 2..31.

Index layout (index: name #hex, and the UI role mapped onto it):

    0  key/black   #000000  sprite colour key (libriv default)
    1  font/white  #FFFFFF  font colour-remap channel (libriv default)
    2  shadow1     #14101c
    3  shadow2     #1c1626  RG_UI_COLOR_PANEL
    4  shadow3     #241d31  RG_UI_COLOR_BG
    5  shadow4     #2e2438
    6  stone1      #3a3742
    7  stone2      #4d4956  RG_UI_COLOR_BORDER
    8  stone3      #635e6e
    9  stone4      #7d7788
   10  stone5      #9a94a6
   11  bone1       #b7ac97  RG_UI_COLOR_TEXT_DIM
   12  bone2       #cfc4ad
   13  bone3       #e4dac2  RG_UI_COLOR_TEXT
   14  bone4       #f4ecd8
   15  ember1      #5a3a1a
   16  ember2      #8a5a20
   17  ember3      #c08a2e
   18  ember4      #e6b450  RG_UI_COLOR_GOLD
   19  ember5      #ffd98a  RG_UI_COLOR_HIGHLIGHT
   20  blood1      #3a0e12
   21  blood2      #6b1620
   22  blood3      #a01f2b  RG_UI_COLOR_HP
   23  blood4      #d43a3a  RG_UI_COLOR_DANGER
   24  blood5      #ff6b5a
   25  moss1       #24351a
   26  moss2       #4a6b26
   27  moss3       #7fae3a
   28  arcane1     #1e2a4a
   29  arcane2     #2f4a7a
   30  arcane3     #5a78c0  RG_UI_COLOR_MP
   31  arcane4     #8a5ad0
"""

# RIV default palette constants (riv_types.nelua), kept by libriv with red
# in the low byte; the *displayed* RGB of a default colour is bswap(value).
RIV_DEFAULT_CONSTANTS = {
    "BLACK": 0,
    "WHITE": 16777215,
    "LIGHTGREY": 14405061,
    "GREY": 7498600,
    "DARKSLATE": 2429976,
    "SLATE": 5781045,
    "LIGHTSLATE": 11966347,
    "LIGHTTEAL": 15329630,
    "LIGHTBLUE": 14454824,
    "BLUE": 10957080,
    "DARKERGREEN": 3748357,
    "DARKGREEN": 4284160,
    "GREEN": 3912200,
    "LIGHTGREEN": 4322887,
    "LIGHTYELLOW": 7733224,
    "LIGHTPEACH": 8568571,
    "PEACH": 5347294,
    "LIGHTBROWN": 3238070,
    "BROWN": 2509194,
    "DARKBROWN": 1317958,
    "DARKERBROWN": 854302,
    "DARKRED": 855410,
    "RED": 2368730,
    "LIGHTRED": 4456703,
    "ORANGE": 1076975,
    "GOLD": 1158124,
    "YELLOW": 1108460,
    "LIGHTPINK": 9276919,
    "PINK": 7163641,
    "DARKPINK": 5776577,
    "PURPLE": 5378692,
    "DARKPURPLE": 3868733,
}

START_COL = 2  # riv_load_palette start: custom colours fill indices 2..31
KEY_INDEX = 0  # sprite colour key (alpha=0); opaque pure black is forbidden
FONT_INDEX = 1  # riv_draw_text remaps palette index 1 to the requested colour

# (index, name, #rrggbb) for the 30 custom colours, in PLTE order.
RG_COLORS = [
    (2, "shadow1", "#14101c"),
    (3, "shadow2", "#1c1626"),
    (4, "shadow3", "#241d31"),
    (5, "shadow4", "#2e2438"),
    (6, "stone1", "#3a3742"),
    (7, "stone2", "#4d4956"),
    (8, "stone3", "#635e6e"),
    (9, "stone4", "#7d7788"),
    (10, "stone5", "#9a94a6"),
    (11, "bone1", "#b7ac97"),
    (12, "bone2", "#cfc4ad"),
    (13, "bone3", "#e4dac2"),
    (14, "bone4", "#f4ecd8"),
    (15, "ember1", "#5a3a1a"),
    (16, "ember2", "#8a5a20"),
    (17, "ember3", "#c08a2e"),
    (18, "ember4", "#e6b450"),
    (19, "ember5", "#ffd98a"),
    (20, "blood1", "#3a0e12"),
    (21, "blood2", "#6b1620"),
    (22, "blood3", "#a01f2b"),
    (23, "blood4", "#d43a3a"),
    (24, "blood5", "#ff6b5a"),
    (25, "moss1", "#24351a"),
    (26, "moss2", "#4a6b26"),
    (27, "moss3", "#7fae3a"),
    (28, "arcane1", "#1e2a4a"),
    (29, "arcane2", "#2f4a7a"),
    (30, "arcane3", "#5a78c0"),
    (31, "arcane4", "#8a5ad0"),
]


def bswap24(value):
    """Swap red and blue bytes: libriv's 0x00RRGGBB <-> 0x00BBGGRR order."""
    return ((value & 0xFF) << 16) | (value & 0xFF00) | ((value >> 16) & 0xFF)


def hex_to_rgb(hex_str):
    """'#rrggbb' -> (r, g, b) tuple."""
    value = int(hex_str[1:], 16)
    return ((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF)


def hex_to_int(hex_str):
    """'#rrggbb' -> int 0xRRGGBB."""
    return int(hex_str[1:], 16)


def displayed_defaults():
    """The RGB triples the 32 libriv default colours show on screen."""
    return {bswap24(v) for v in RIV_DEFAULT_CONSTANTS.values()}


def check():
    """Validate the layout: contiguous indices, unique colours, no dedup skip.

    Raises AssertionError on any violation — importers call this so a bad
    edit fails loudly before a PNG is ever written.
    """
    assert len(RG_COLORS) == 30, "expected 30 custom colours"
    for position, (index, name, hex_str) in enumerate(RG_COLORS):
        assert index == START_COL + position, f"{name}: index {index} not contiguous"
        assert len(hex_str) == 7 and hex_str[0] == "#", f"{name}: bad hex {hex_str}"

    hexes = [h for _, _, h in RG_COLORS]
    assert len(set(hexes)) == len(hexes), "duplicate colour in the ramp"

    defaults = displayed_defaults()
    for _, name, hex_str in RG_COLORS:
        value = hex_to_int(hex_str)
        assert value not in (0x000000, 0xFFFFFF), (
            f"{name}: pure black/white belong to indices {KEY_INDEX}/{FONT_INDEX}"
        )
        assert bswap24(value) not in defaults, (
            f"{name} ({hex_str}) collides with a default RIV colour as "
            "displayed — riv_load_palette would skip it and shift every "
            "later index"
        )


def role_index_table():
    """(ui role, index, name, hex) rows mirroring rg_ui_color() in the C."""
    by_index = {i: (n, h) for i, n, h in RG_COLORS}
    return [
        ("RG_UI_COLOR_BG", 4),
        ("RG_UI_COLOR_PANEL", 3),
        ("RG_UI_COLOR_BORDER", 7),
        ("RG_UI_COLOR_TEXT", 13),
        ("RG_UI_COLOR_TEXT_DIM", 11),
        ("RG_UI_COLOR_HIGHLIGHT", 19),
        ("RG_UI_COLOR_GOLD", 18),
        ("RG_UI_COLOR_HP", 22),
        ("RG_UI_COLOR_MP", 30),
        ("RG_UI_COLOR_DANGER", 23),
    ]


check()

if __name__ == "__main__":
    for index, name, hex_str in RG_COLORS:
        marker = ""
        for role, role_i in role_index_table():
            if role_i == index:
                marker = f"  <- {role}"
        print(f"{index:2d} {name:8s} {hex_str}{marker}")
