"""Render a RIV screenshot PNG as a coloured block map in the terminal text.

Development aid: the 240x136 framebuffer is too wide to print pixel by pixel,
so each SCALExSCALE block is collapsed to its most frequent colour and shown as
a character, with a legend mapping characters back to the RAVENGROUNDS palette.

Usage:
    python3 tools/screenshot_ascii.py SHOT.png [scale]
"""

import sys
from collections import Counter
from pathlib import Path

from PIL import Image

import rg_palette as P

# Characters used in the map, most frequent first. Space = background.
CHARS = " .:-=+*#%@&$XWMB8QOZ0abcdefghijklmnopqrstuvwxyz"

# Default libriv palette as displayed (bswap of the stored constants).
DEFAULT_DISPLAY = {P.bswap24(v) for v in P.RIV_DEFAULT_CONSTANTS.values()}


def build_lookup():
    """0xRRGGBB -> (name, index) for every colour the cartridge can show."""
    lookup = {}
    lookup[0x000000] = ("black/key", 0)
    lookup[0xFFFFFF] = ("white/font", 1)
    for index, name, hex_str in P.RG_COLORS:
        lookup[P.hex_to_int(hex_str)] = (name, index)
    for rgb in DEFAULT_DISPLAY:
        lookup.setdefault(rgb, ("riv-default", -1))
    return lookup


def main(argv):
    if not argv:
        print(__doc__)
        return 1
    path = Path(argv[0])
    scale = int(argv[1]) if len(argv) > 1 else 3
    lookup = build_lookup()

    image = Image.open(path).convert("RGB")
    width, height = image.size
    raw = image.tobytes()
    pixels = [
        ((raw[i] << 16) | (raw[i + 1] << 8) | raw[i + 2])
        for i in range(0, len(raw), 3)
    ]

    # Collapse to blocks.
    grid = []
    for by in range(0, height, scale):
        row = []
        for bx in range(0, width, scale):
            counter = Counter()
            for y in range(by, min(by + scale, height)):
                base = y * width
                for x in range(bx, min(bx + scale, width)):
                    counter[pixels[base + x]] += 1
            row.append(counter.most_common(1)[0][0])
        grid.append(row)

    # Assign characters by frequency, background first.
    frequency = Counter(value for row in grid for value in row)
    char_for = {}
    for value, _ in frequency.most_common():
        char_for[value] = CHARS[len(char_for)]
    sys.stdout.write("   " + "".join(str((c // 10) % 10) for c in range(len(grid[0]))) + "\n")

    print(f"{path.name}: {width}x{height}, block {scale}x{scale}")
    for row_index, row in enumerate(grid):
        line = "".join(char_for[value] for value in row)
        print(f"{row_index * scale:3d}{line}")

    print("\nlegend (char  colour  palette index):")
    for value, count in frequency.most_common():
        name, index = lookup.get(value, ("off-palette", -1))
        print(
            f"  '{char_for[value]}'  #{value:06X}  {name}{'' if index < 0 else f' [{index}]'}"
            f"  x{count}"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
