#!/usr/bin/env python3
"""Generate ordered-dither overlays for the dark-fantasy UI.

The masks are index-colour PNGs at the reference 240x136, meant to be drawn on
top of a scene with `riv_draw_image_rect` under a colour key of 0: every pixel
that keeps the given palette index lights up and every other pixel stays
transparent, so a single blit yields a half-tone haze over whatever is behind
it. That is what lets an impact read as light rather than as a painted rect.

A pixel is lit when `(x + y) % period == 0`, i.e. a diagonal hatch:

  period 2 -> 50% checker, a solid flash
  period 4 -> 25% stripes, an engraving-like haze

The pattern is a pure function of (x, y) with no randomness, so the assets
regenerate byte-identically and this file alone audits them.

Two masks are shipped and read by `rg_ui_draw`:

  assets/art/dither.png     period 4, HIGHLIGHT, a faint full-screen impact
  assets/art/dither_hit.png period 2, BONE4,     a struck portrait

Usage:
  tools/make_dither.py                            # write both shipped masks
  tools/make_dither.py out.png --index 19 --period 2
"""

from __future__ import annotations

import argparse
import os
import sys

from PIL import Image

# Reference resolution every UI asset is authored against (ADR-0003).
WIDTH = 240
HEIGHT = 136

# Palette indices used by the shipped masks; both are defined in
# tools/rg_palette.py, the single source of truth for the palette.
PAL_KEY = 0  # colour key: transparent under riv_make_image
PAL_HIGHLIGHT = 19  # ember5 #ffd98a
PAL_BONE = 14  # bone4 #f4ecd8

# (path, palette index, period) for each shipped mask.
SHIPPED = [
    ("dither.png", PAL_HIGHLIGHT, 4),
    ("dither_hit.png", PAL_BONE, 2),
]


def build(index: int, period: int) -> Image.Image:
    """A WIDTH x HEIGHT index-colour image with the diagonal hatch applied."""
    if period < 1:
        raise ValueError("period must be >= 1")
    if not 0 <= index < 256:
        raise ValueError("palette index must be in 0..255")

    # Mode "P" stores palette indices directly, which is what libriv's
    # riv_make_image expects (it remaps against riv_load_palette).
    image = Image.new("P", (WIDTH, HEIGHT))
    image.putpalette([0, 0, 0] * 256)
    palette = image.getpalette()
    # The mask only ever holds `index`, so a single palette slot suffices; the
    # value itself is irrelevant to libriv, which keys on the index.
    palette[index * 3:index * 3 + 3] = [index, index, index]
    image.putpalette(palette)

    # Transparent (key) pixels must read as index 0 for the colour key.
    pixels = image.load()
    for y in range(HEIGHT):
        for x in range(WIDTH):
            pixels[x, y] = index if (x + y) % period == 0 else PAL_KEY
    return image


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output", nargs="?", help="output PNG (defaults to the shipped masks)")
    parser.add_argument("--index", type=int, default=PAL_HIGHLIGHT,
                        help="palette index to light up (default: %(default)s)")
    parser.add_argument("--period", type=int, default=4,
                        help="hatch period; 2 = 50%% checker, 4 = 25%% stripes "
                             "(default: %(default)s)")
    parser.add_argument("--art-dir", default=os.path.join("assets", "art"),
                        help="directory for the shipped masks (default: %(default)s)")
    args = parser.parse_args(argv)

    if args.output is not None:
        build(args.index, args.period).save(args.output)
        return 0

    for name, index, period in SHIPPED:
        path = os.path.join(args.art_dir, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        build(index, period).save(path)
        print(f"wrote {path} (index {index}, period {period})")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
