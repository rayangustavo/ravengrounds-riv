#!/usr/bin/env python3
"""Build the RAVENGROUNDS bitmap fonts from their text definitions.

Each font lives in `tools/fonts/*.txt` as ASCII art: one block per glyph, a
`glyph <code> <name>` header followed by exactly H rows of exactly W columns
of `X` (ink) and `.` (empty). The text file is the *source of truth* — it can
be diffed, reviewed and edited without an image editor, and this script turns
it into the index-colour PNG that libriv reads.

Why the layout is what it is (ADR-0003, and validated against the pinned
libriv): `riv_draw_text_ex` indexes sprites with the raw character byte, so
the sheet must be directly addressable by ASCII. It is a grid of 16 columns
x 8 rows of cells, cell index == character code, hence cells 0..31 and 127
stay empty and 32..126 carry the glyphs.

  glyph 4x6  cell 5x7  (4x6 glyph + 1px right gap, 1px bottom gap)
             advance 5 -> 48 body columns across the 240px screen
             line height 7
  glyph 6x8  cell 7x9  (6x8 glyph + 1px right gap, 1px bottom gap)
             advance 7 -> 34 title columns
             line height 9

The padding column/row *is* the letter spacing and the line leading. Plain
`riv_draw_text` would add a second gap (it passes `spacing = size` to
`riv_draw_text_ex`), so the renderer draws with `spacing = 0` and the advance is
exactly `cell_w * scale`.

Ink is written as palette index 1 (pure white), because `riv_draw_text_ex`
remaps index 1 to the requested colour (`riv.draw.pal[1] = col`) — so one
glyph plate serves every colour in the palette. Index 0 is the colour key.

Usage:
  tools/make_font.py                 # write both shipped fonts
  tools/make_font.py --check         # parse and validate only, write nothing
"""

from __future__ import annotations

import argparse
import os
import sys

from PIL import Image

# Palette conventions (see tools/rg_palette.py): 0 is the colour key that
# riv_make_image drops, 1 is the font's colour-remap channel.
PAL_KEY = 0
PAL_INK = 1

# Default locations are resolved from this file so the script works from any
# working directory — a build step that silently depends on $PWD is a trap.
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Sprite grid: 16 cells across x 8 down = 128 slots indexed by the byte value.
SHEET_COLS = 16
SHEET_ROWS = 8
FIRST_CODE = 32   # space
LAST_CODE = 126   # tilde


class FontSource:
    """A parsed `tools/fonts/*.txt` definition: cell size plus glyph pixels."""

    def __init__(self, path: str, glyph_w: int, glyph_h: int):
        self.path = path
        self.glyph_w = glyph_w
        self.glyph_h = glyph_h
        # cell size = glyph + 1px breathing room on the right and bottom
        self.cell_w = glyph_w + 1
        self.cell_h = glyph_h + 1
        self.glyphs: dict[int, list[str]] = {}
        self._parse()

    def _parse(self) -> None:
        with open(self.path, encoding="utf-8") as handle:
            lines = handle.read().splitlines()

        code = None
        rows: list[str] = []
        for lineno, line in enumerate(lines, start=1):
            stripped = line.strip()
            if not stripped or stripped.startswith(";"):
                continue
            if stripped.startswith("glyph "):
                if code is not None:
                    self._store(code, rows, lineno)
                parts = stripped.split()
                try:
                    code = int(parts[1])
                except (IndexError, ValueError) as exc:
                    raise ValueError(f"{self.path}:{lineno}: bad glyph header "
                                     f"{stripped!r}") from exc
                if not FIRST_CODE <= code <= LAST_CODE:
                    raise ValueError(f"{self.path}:{lineno}: code {code} outside "
                                     f"{FIRST_CODE}..{LAST_CODE}")
                if code in self.glyphs:
                    raise ValueError(f"{self.path}:{lineno}: code {code} defined twice")
                rows = []
                continue
            if code is None:
                raise ValueError(f"{self.path}:{lineno}: glyph data before any header")
            rows.append(line.rstrip("\n"))
        if code is not None:
            self._store(code, rows, len(lines))

        missing = [c for c in range(FIRST_CODE, LAST_CODE + 1)
                   if c not in self.glyphs]
        if missing:
            raise ValueError(f"{self.path}: {len(missing)} missing glyphs: "
                             + " ".join(chr(c) for c in missing))

    def _store(self, code: int, rows: list[str], lineno: int) -> None:
        if len(rows) != self.glyph_h:
            raise ValueError(f"{self.path}: glyph {code} ({chr(code)!r}) has "
                             f"{len(rows)} rows, expected {self.glyph_h}")
        for row in rows:
            if len(row) != self.glyph_w:
                raise ValueError(f"{self.path}: glyph {code} ({chr(code)!r}) row "
                                 f"{row!r} is {len(row)} cols, expected {self.glyph_w}")
            bad = set(row) - set("X.")
            if bad:
                raise ValueError(f"{self.path}: glyph {code} ({chr(code)!r}) has "
                                 f"invalid characters {sorted(bad)!r}")
        self.glyphs[code] = rows

    @property
    def sheet_size(self) -> tuple[int, int]:
        return (SHEET_COLS * self.cell_w, SHEET_ROWS * self.cell_h)

    def build(self) -> Image.Image:
        """The index-colour sheet: index 1 where ink is, 0 everywhere else."""
        width, height = self.sheet_size
        image = Image.new("P", (width, height))
        image.putpalette([0, 0, 0] * 256)

        palette = image.getpalette()
        # The only two values the sheet ever holds; libriv keys on the index,
        # so the RGB bytes just need to make the PNG round-trip honestly.
        palette[PAL_KEY * 3:PAL_KEY * 3 + 3] = [0, 0, 0]
        palette[PAL_INK * 3:PAL_INK * 3 + 3] = [255, 255, 255]
        image.putpalette(palette)

        pixels = image.load()
        for code, rows in self.glyphs.items():
            cell_x = (code % SHEET_COLS) * self.cell_w
            cell_y = (code // SHEET_COLS) * self.cell_h
            for gy, row in enumerate(rows):
                for gx, ch in enumerate(row):
                    if ch == "X":
                        pixels[cell_x + gx, cell_y + gy] = PAL_INK
        return image


# (definition, glyph size, shipped png name)
FONTS = [
    ("rg_font4x6.txt", (4, 6), "font4x6.png"),
    ("rg_font6x8.txt", (6, 8), "font6x8.png"),
]


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true",
                        help="parse and validate the definitions without writing")
    parser.add_argument("--src-dir", default=os.path.join("tools", "fonts"),
                        help="directory holding the glyph definitions")
    parser.add_argument("--art-dir", default=os.path.join("assets", "art"),
                        help="directory for the shipped sheets")
    args = parser.parse_args(argv)

    failed = False
    for name, (glyph_w, glyph_h), output in FONTS:
        path = os.path.join(args.src_dir, name)
        try:
            font = FontSource(path, glyph_w, glyph_h)
        except (OSError, ValueError) as exc:
            print(f"FAIL {path}: {exc}", file=sys.stderr)
            failed = True
            continue
        width, height = font.sheet_size
        if args.check:
            print(f"ok   {path}: {len(font.glyphs)} glyphs, {glyph_w}x{glyph_h} "
                  f"cell {font.cell_w}x{font.cell_h}, sheet {width}x{height}")
            continue
        os.makedirs(args.art_dir, exist_ok=True)
        out_path = os.path.join(args.art_dir, output)
        font.build().save(out_path)
        print(f"wrote {out_path} ({width}x{height}, ink index {PAL_INK})")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
