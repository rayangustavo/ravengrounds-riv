"""Knock art back down the RAVENGROUNDS colour ramps.

The 30-colour palette is built as ordered ramps (shadow1..4, stone1..5,
bone1..4, ember1..5, blood1..5, moss1..3, arcane1..4). Painted backdrops are
generated at full contrast, which fights the interface drawn over them; pushing
every pixel N steps towards the dark end of its own ramp keeps the hues and the
composition but drops the highlights, so the UI reads clearly on top. The result
stays exactly on the palette.

Negative steps go the other way and lift a muted subject off its backdrop (the
32x32 hero portraits against a dark scene). Steps are clamped to each ramp, and
an unknown colour lands on shadow1, so the tool is total.

Deterministic and idempotent for a given --steps. Purely an offline art tool:
nothing about it reaches the cartridge at run time.

Usage:
    python3 tools/darken.py [--steps N] files...
    python3 tools/darken.py --steps 2 --write assets/art/bg_menu.png
    python3 tools/darken.py --steps -2 --write assets/art/characters32.png
"""

import sys
from pathlib import Path

from PIL import Image

import rg_palette as P

# Ramps ordered dark -> light; index position in the list is the "level".
RAMPS = [
    [2, 3, 4, 5],  # shadow1..4
    [6, 7, 8, 9, 10],  # stone1..5
    [11, 12, 13, 14],  # bone1..4
    [15, 16, 17, 18, 19],  # ember1..5
    [20, 21, 22, 23, 24],  # blood1..5
    [25, 26, 27],  # moss1..3
    [28, 29, 30, 31],  # arcane1..4
]

# index -> (ramp position, level)
LEVEL_OF = {}
for _ramp in RAMPS:
    for _level, _index in enumerate(_ramp):
        LEVEL_OF[_index] = (_ramp, _level)


def shift_index(index, steps):
    """Move `index` along its ramp: steps > 0 darkens, steps < 0 lightens.

    Clamped at both ends of the ramp, so the result always stays in palette.
    """
    ramp, level = LEVEL_OF[index]
    return ramp[max(0, min(len(ramp) - 1, level - steps))]


def build_lookup(steps):
    """0xRRGGBB -> shifted 0xRRGGBB for every custom palette colour."""
    lookup = {0x000000: 0x000000, 0xFFFFFF: 0xFFFFFF}
    for index, _name, hex_str in P.RG_COLORS:
        target = shift_index(index, steps)
        lookup[P.hex_to_int(hex_str)] = P.hex_to_int(
            next(h for i, _, h in P.RG_COLORS if i == target)
        )
    return lookup


def main(argv):
    args = []
    steps = 1
    write = False
    index = 0
    while index < len(argv):
        arg = argv[index]
        if arg == "--write":
            write = True
        elif arg == "--steps":
            index += 1
            steps = int(argv[index])
        elif arg.startswith("--"):
            print(f"unknown option {arg}")
            return 1
        else:
            args.append(arg)
        index += 1

    if not args:
        print(__doc__)
        return 1

    lookup = build_lookup(steps)
    for name in args:
        path = Path(name)
        image = Image.open(path).convert("RGBA")
        data = image.tobytes()
        out = bytearray(data)  # alpha preserved
        changed = 0
        for i in range(0, len(data), 4):
            if data[i + 3] == 0:
                continue
            value = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2]
            target = lookup.get(value, 0x14101C)
            if target != value:
                changed += 1
            out[i] = (target >> 16) & 0xFF
            out[i + 1] = (target >> 8) & 0xFF
            out[i + 2] = target & 0xFF
        result = Image.frombytes("RGBA", image.size, bytes(out))
        action = "written" if write else "would write"
        print(f"{path.name:20s} {image.size[0]}x{image.size[1]} steps={steps} "
              f"changed={changed} {action}")
        if write:
            result.save(path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
