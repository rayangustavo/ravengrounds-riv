#!/usr/bin/env python3
"""Bake depth into the RAVENGROUNDS backdrops (F5).

Painted scenes are flat: every pixel has the same claim on the eye, so the UI
drawn over them — header text, panels, the battle log — has to fight the art
for attention. Two offline passes fix that, exactly as `darken.py` does its
work: no runtime cost, nothing about the result reaches the cartridge logic.

  * A **radial vignette** (elliptical, matching the 240x136 frame) that darkens
    the field towards the corners, leaving the centre — where the action is —
    untouched. Focus, and contrast for anything sitting on the mid-field.
  * A **safe-area scrim** over the header and footer bands, where the HUD
    lives. `--safe-mode flat` lays the exact `RG_UI_COLOR_BG` tone there, which
    matches the cartridge background behind a missing backdrop; `ramp` (the
    default) instead walks the band down the ramp, because the shipped
    backdrops already sit near the ramp floor and a flat fill would *lighten*
    them. Both fade out over a few rows so the band has no hard edge.

Darkening follows the palette ramps one step at a time (see `darken.py`), so
every result stays exactly on the palette; a step is clamped at the ramp floor.
Deterministic. **Not** idempotent: each run darkens again, so apply it once, to
the scenes as painted (after `darken.py`, before packing).

Usage:
    python3 tools/vignette.py --write assets/art/bg_*.png
    python3 tools/vignette.py --max-steps 3 --top 12 --bottom 16 --write bg_shop.png
"""

import sys
from pathlib import Path

from PIL import Image

import rg_palette as P
from darken import shift_index

# The colour the flat scrim fills with: shadow3, RG_UI_COLOR_BG.
BG_INT = P.hex_to_int(next(h for i, _n, h in P.RG_COLORS if i == 4))


def build_ramp_lookup(max_steps):
    """steps -> {displayed color int -> darkened displayed color int}."""
    tables = []
    for steps in range(max_steps + 1):
        table = {0x000000: 0x000000, 0xFFFFFF: 0xFFFFFF}
        for index, _name, hex_str in P.RG_COLORS:
            target = shift_index(index, steps)
            table[P.hex_to_int(hex_str)] = P.hex_to_int(
                next(h for i, _, h in P.RG_COLORS if i == target)
            )
        tables.append(table)
    return tables


def band_profile(distance, thickness, span):
    """Scrim strength for a pixel `distance` from an edge.

    1.0 inside the band of `thickness`, then a linear fade over `span` rows.
    """
    if distance < thickness:
        return 1.0
    fade = distance - thickness
    if fade < span:
        return 1.0 - (fade + 1) / (span + 1)
    return 0.0


def main(argv):
    write = False
    max_steps = 2
    top = 10
    bottom = 14
    span = 5
    safe_mode = "ramp"
    inner = 0.35
    args = []
    index = 0
    while index < len(argv):
        arg = argv[index]
        if arg == "--write":
            write = True
        elif arg == "--max-steps":
            index += 1
            max_steps = int(argv[index])
        elif arg == "--top":
            index += 1
            top = int(argv[index])
        elif arg == "--bottom":
            index += 1
            bottom = int(argv[index])
        elif arg == "--span":
            index += 1
            span = int(argv[index])
        elif arg == "--safe-mode":
            index += 1
            safe_mode = argv[index]
        elif arg == "--inner":
            index += 1
            inner = float(argv[index])
        elif arg.startswith("--"):
            print(f"unknown option {arg}")
            return 1
        else:
            args.append(arg)
        index += 1

    if not args:
        print(__doc__)
        return 1
    if safe_mode not in ("ramp", "flat"):
        print(f"unknown --safe-mode {safe_mode}")
        return 1

    tables = build_ramp_lookup(max_steps * 2)
    last = len(tables) - 1

    for name in args:
        path = Path(name)
        image = Image.open(path).convert("RGBA")
        width, height = image.size
        data = image.tobytes()
        out = bytearray(data)
        changed = 0
        for y in range(height):
            ny = (y - (height - 1) / 2.0) / (height / 2.0)
            safe = max(band_profile(y, top, span), band_profile(height - 1 - y, bottom, span))
            for x in range(width):
                i = (y * width + x) * 4
                if data[i + 3] == 0:
                    continue
                nx = (x - (width - 1) / 2.0) / (width / 2.0)
                radius = nx * nx + ny * ny
                steps = max(0.0, (radius - inner) / (2.0 - inner)) * max_steps
                if safe_mode == "ramp":
                    steps += safe * max_steps
                steps = min(last, int(steps + 0.5))

                value = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2]
                target = tables[steps].get(value, value)
                if safe_mode == "flat":
                    if safe >= 1.0:
                        target = BG_INT
                    elif safe > 0.0 and (x + y) % 2 == 0:
                        target = BG_INT
                if target != value:
                    changed += 1
                out[i] = (target >> 16) & 0xFF
                out[i + 1] = (target >> 8) & 0xFF
                out[i + 2] = target & 0xFF

        result = Image.frombytes("RGBA", image.size, bytes(out))
        print(
            f"{path.name:16s} {width}x{height} vignette={max_steps} "
            f"safe={safe_mode}({top}/{bottom}) changed={changed} "
            f"{'written' if write else 'would write'}"
        )
        if write:
            result.save(path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
