#!/usr/bin/env python3
"""Build `assets/art/chrome8.png` from its ASCII text definition.

The dark-fantasy chrome for the *small* list panels (F4.3): a 2px ink+gold trim
plus the ornaments that sit on it (corner caps, edge studs, cursors, rules,
gems). The 8x8-trim `ui8.png` frame cannot reach a panel narrower than 16px
because its corner tiles are a full 8x8; this sheet's frame is drawn as
rectangle fills by `rg_ui_draw_frame9_trim2` and the cells here carry only the
ornaments layered on top.

The layout mirrors `make_font.py`: `tools/chrome/chrome8.txt` is the source of
truth (diffable, reviewable without an image editor) and this script turns it
into the index-colour PNG libriv reads. Cells are 8x8, 8 columns x 4 rows =
32 cells, cell index == row * 8 + col.

Usage:
    python3 tools/make_chrome.py            # write the PNG
    python3 tools/make_chrome.py --check    # fail if the PNG is stale
"""

import sys
from pathlib import Path

from PIL import Image

import rg_palette as P

ROOT = Path(__file__).resolve().parent.parent
CHROME_TXT = ROOT / "tools" / "chrome" / "chrome8.txt"
OUT_PNG = ROOT / "assets" / "art" / "chrome8.png"

COLS = 8
ROWS = 4
CELL = 8

# Name -> RGBA from the single source of truth, plus the transparent key.
COLORS = {name: P.hex_to_rgb(hex_value) for _idx, name, hex_value in P.RG_COLORS}

# ASCII char -> colour name. '.' is the transparent colour key (index 0).
CHAR_MAP = {
    "k": "shadow1",
    "p": "shadow2",
    "g": "shadow3",
    "s": "stone1",
    "S": "stone2",
    "b": "bone1",
    "B": "bone3",
    "w": "bone4",
    "e": "ember2",
    "E": "ember3",
    "G": "ember4",
    "h": "ember5",
    "r": "blood3",
    "R": "blood4",
    "m": "moss3",
    "a": "arcane3",
    "A": "arcane4",
}


def parse(text):
    """Return {cell_index: [8 rows of 8 chars]} from the source text."""
    cells = {}
    current = None
    for lineno, raw in enumerate(text.splitlines(), start=1):
        line = raw.rstrip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("glyph"):
            parts = line.split()
            if len(parts) < 2:
                raise ValueError(f"line {lineno}: malformed glyph header")
            current = int(parts[1])
            if current in cells:
                raise ValueError(f"line {lineno}: duplicate cell {current}")
            cells[current] = []
            continue
        if current is None:
            raise ValueError(f"line {lineno}: art before any 'glyph' header")
        if len(line) != CELL:
            raise ValueError(f"line {lineno}: {len(line)} columns, expected {CELL}")
        cells[current].append(line)

    for index, rows in cells.items():
        if len(rows) != CELL:
            raise ValueError(f"cell {index}: {len(rows)} rows, expected {CELL}")
        unknown = {c for row in rows for c in row} - set(CHAR_MAP) - {"."}
        if unknown:
            raise ValueError(f"cell {index}: unknown chars {sorted(unknown)}")
    return cells


def build(cells):
    """Render the parsed cells into an index-colour image."""
    # Palette: index 0 = black (the colour key), 1 = white (reserved for the
    # font channel), 2..31 = the RAVENGROUNDS ramp. Pixels are written as
    # indices so the PNG is already on the palette.
    palette = [(0, 0, 0), (255, 255, 255)]
    index_of = {}
    for i, (_idx, name, hex_value) in enumerate(P.RG_COLORS, start=2):
        palette.append(P.hex_to_rgb(hex_value))
        index_of[name] = i

    image = Image.new("P", (COLS * CELL, ROWS * CELL), 0)
    flat = []
    for rgba in palette:
        flat.extend(rgba)
    image.putpalette(flat)

    pixels = image.load()
    for index in range(COLS * ROWS):
        rows = cells.get(index, ["." * CELL] * CELL)
        cx = (index % COLS) * CELL
        cy = (index // COLS) * CELL
        for y, row in enumerate(rows):
            for x, char in enumerate(row):
                if char == ".":
                    pixels[cx + x, cy + y] = 0
                else:
                    pixels[cx + x, cy + y] = index_of[CHAR_MAP[char]]
    return image


def main(argv):
    if not CHROME_TXT.exists():
        print(f"missing {CHROME_TXT}", file=sys.stderr)
        return 1

    cells = parse(CHROME_TXT.read_text())
    image = build(cells)

    if "--check" in argv:
        if not OUT_PNG.exists():
            print(f"{OUT_PNG} is missing; run tools/make_chrome.py", file=sys.stderr)
            return 1
        if image.convert("P").tobytes() != Image.open(OUT_PNG).convert("P").tobytes():
            print(f"{OUT_PNG} is stale; run tools/make_chrome.py", file=sys.stderr)
            return 1
        print(f"{OUT_PNG} is up to date")
        return 0

    image.save(OUT_PNG)
    print(f"wrote {OUT_PNG} ({image.width}x{image.height}, {COLS * ROWS} cells)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
