#!/usr/bin/env python3
"""Print a RAVENGROUNDS bitmap font as ASCII art — the way to *look* at it.

This is the review instrument for `tools/fonts/*.txt`: every glyph is dumped
as `#` (ink) and `.` (empty) exactly as it will land on screen, so
readability, collisions and spacing can be judged without an image viewer.

It also renders whole strings using the real cell metrics, which is how the
advance gets *measured* rather than deduced:

  tools/font_sheet.py "IIIIIIIIII"          # body font, count the columns
  tools/font_sheet.py --font head "RAVEN"
  tools/font_sheet.py --grid                 # every glyph as a block
  tools/font_sheet.py --grid --font head
  tools/font_sheet.py --probe                # advance + line-height check

Usage:
  tools/font_sheet.py [--font body|head] [--grid] [--scale N] [text ...]
"""

from __future__ import annotations

import argparse
import os
import sys

from make_font import FontSource, FONTS

INK = "#"
EMPTY = "."


def load(font_key: str) -> FontSource:
    name, (glyph_w, glyph_h), _ = next(f for f in FONTS if font_key in f[0])
    here = os.path.dirname(os.path.abspath(__file__))
    return FontSource(os.path.join(here, "fonts", name), glyph_w, glyph_h)


def glyph_text(font: FontSource, code: int, scale: int = 1) -> list[str]:
    """One glyph as ASCII rows, expanded to `scale` and padded to the cell."""
    rows = font.glyphs.get(code, ["." * font.glyph_w] * font.glyph_h)
    out = []
    for row in rows:
        expanded = "".join(ch * scale for ch in row)
        padded = expanded + EMPTY * (font.cell_w * scale - len(expanded))
        out.extend([padded] * scale)
    # pad the breathing row so every glyph block is a full cell tall
    while len(out) < font.cell_h * scale:
        out.append(EMPTY * (font.cell_w * scale))
    return out


def render_text(font: FontSource, text: str, scale: int = 1) -> list[str]:
    """Lay a string out left-to-right at advance = cell_w * scale."""
    line_h = font.cell_h * scale
    lines: list[list[str]] = [[]]  # one accumulator per output row

    for ch in text:
        if ch == "\n":
            lines.append([])
            continue
        acc = lines[-1]
        # Rows are string accumulators, so they must start empty: seeding them
        # with a dot would prepend one to the first glyph of every line.
        while len(acc) < line_h:
            acc.append("")
        for i, row in enumerate(glyph_text(font, ord(ch), scale)[:line_h]):
            acc[i] += row

    out: list[str] = []
    for line in lines:
        while len(line) < line_h:
            line.append("")
        width = max((len(r) for r in line), default=0)
        out.extend(r.ljust(width, EMPTY) for r in line)
    return out


def dump_grid(font: FontSource, codes: list[int], scale: int = 1) -> None:
    """Glyphs side by side in rows of `cols`, with a caption line beneath."""
    cols = 8
    cell_w = font.cell_w * scale
    cell_h = font.cell_h * scale
    for start in range(0, len(codes), cols):
        chunk = codes[start:start + cols]
        for y in range(cell_h):
            print("  ".join(glyph_text(font, c, scale)[y] for c in chunk))
        print("  ".join(f"{chr(c)!r}".center(cell_w) for c in chunk))
        print()


def probe(font: FontSource, scale: int = 1) -> None:
    """Measure the advance and line height the renderer will actually use."""
    advance = font.cell_w * scale
    line_h = font.cell_h * scale
    bar = "I" * 10
    art = render_text(font, bar, scale)
    widths = {len(r) for r in art}
    expected = advance * len(bar)
    print(f"glyph {font.glyph_w}x{font.glyph_h}  cell {font.cell_w}x{font.cell_h}"
          f"  scale {scale}")
    print(f"advance      = {advance} px/char")
    print(f"line height  = {line_h} px")
    print(f"columns @240 = {240 // advance}")
    print(f"render {bar!r} -> width {sorted(widths)} px"
          f" (expected {expected})")
    if widths == {expected}:
        print("ADVANCE OK")
    else:
        print("ADVANCE MISMATCH")
    for row in art:
        print(row)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("text", nargs="*", help="string(s) to render")
    parser.add_argument("--font", choices=("body", "head", "4x6", "6x8"),
                        default="body", help="which sheet (default: %(default)s)")
    parser.add_argument("--grid", action="store_true",
                        help="dump every glyph as a block")
    parser.add_argument("--probe", action="store_true",
                        help="print the measured metrics for a 10x I bar")
    parser.add_argument("--scale", type=int, default=1,
                        help="magnification for review (default: %(default)s)")
    args = parser.parse_args(argv)

    key = {"body": "4x6", "head": "6x8", "4x6": "4x6", "6x8": "6x8"}[args.font]
    font = load(key)
    scale = max(1, args.scale)

    if args.probe:
        probe(font, scale)
        return 0
    if args.grid:
        dump_grid(font, list(range(32, 127)), scale)
        return 0
    if not args.text:
        parser.print_help()
        return 1

    for text in args.text:
        for row in render_text(font, text, scale):
            print(row)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
