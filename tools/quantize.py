"""Snap authored PNGs to the RAVENGROUNDS palette — offline, deterministic.

The runtime re-quantises every image it loads (nearest colour in libriv's
low-red uint32 order). Snapping offline makes that pass an exact match, and
enforces the cartridge conventions:

* alpha < 128 becomes fully transparent (index 0 at runtime, skipped by the
  draw because every riv_make_image call passes color_key 0); alpha >= 128
  becomes fully opaque. No half-transparent pixels survive — libriv only
  treats alpha == 0 as transparent, so soft edges would render as junk.
* opaque pixels snap to the nearest colour among index >= 1 (white + the 30
  custom colours). Opaque pure black never survives: index 0 is the colour
  key, so black snaps to shadow1 (#14101c).

Idempotent (second run changes nothing) and deterministic. Never touches
palette.png.

Usage:
    python3 tools/quantize.py FILE.png ...        # report (default)
    python3 tools/quantize.py --write FILE.png ...  # rewrite in place
"""

import sys
from pathlib import Path

from PIL import Image

import rg_palette as P

ALPHA_THRESHOLD = 128  # alpha < this -> transparent, else opaque


def build_candidates():
    """[(r, g, b)] of every opaque-usable colour, in ascending index order.

    White (index 1) first, then the custom ramp (indices 2..31), so
    nearest-colour tie-breaks deterministically towards the lower index.
    """
    candidates = [(255, 255, 255)]
    candidates.extend(P.hex_to_rgb(hex_str) for _, _, hex_str in P.RG_COLORS)
    return candidates


CANDIDATES = build_candidates()


def nearest(candidate_rgb):
    r, g, b = candidate_rgb
    best = None
    best_dist = None
    for option in CANDIDATES:
        dist = (
            (r - option[0]) ** 2 + (g - option[1]) ** 2 + (b - option[2]) ** 2
        )
        if best_dist is None or dist < best_dist:
            best = option
            best_dist = dist
    return best


def quantize_image(image):
    """RGBA image -> RGBA image snapped to the palette (same size)."""
    raw = image.convert("RGBA").tobytes()
    out = bytearray(len(raw))
    for i in range(0, len(raw), 4):
        alpha = raw[i + 3]
        if alpha < ALPHA_THRESHOLD:
            continue  # stays (0, 0, 0, 0): fully transparent
        snapped = nearest((raw[i], raw[i + 1], raw[i + 2]))
        out[i] = snapped[0]
        out[i + 1] = snapped[1]
        out[i + 2] = snapped[2]
        out[i + 3] = 255
    return Image.frombytes("RGBA", image.size, bytes(out))


def process(path, write):
    original = Image.open(path)
    source = original.convert("RGBA")
    snapped = quantize_image(source)

    raw_source = source.tobytes()
    raw_snapped = snapped.tobytes()
    before = {
        raw_source[i : i + 3]
        for i in range(0, len(raw_source), 4)
        if raw_source[i + 3] >= ALPHA_THRESHOLD
    }
    after = {
        raw_snapped[i : i + 3]
        for i in range(0, len(raw_snapped), 4)
        if raw_snapped[i + 3] > 0
    }
    transparent = sum(
        1 for i in range(3, len(raw_snapped), 4) if raw_snapped[i] == 0
    )
    changed = raw_snapped != raw_source

    status = "quantized" if changed else "ok"
    print(
        f"{path.name:22s} {source.size[0]:4d}x{source.size[1]:<4d} "
        f"opaque colors {len(before):4d} -> {len(after):2d}  transparent px {transparent:6d}  {status}"
    )
    if original.mode == "P":
        print("  note: indexed PNG; colors read through its own PLTE")

    if write:
        if path.name == "palette.png":
            raise SystemExit("refusing to quantize palette.png")
        # Idempotency guard: re-quantizing the output must be a no-op.
        again = quantize_image(snapped)
        assert again.tobytes() == snapped.tobytes(), f"{path}: not idempotent"
        snapped.save(path)


def main(argv):
    write = False
    args = []
    for arg in argv:
        if arg == "--write":
            write = True
        elif arg in ("-h", "--help"):
            print(__doc__)
            return 0
        else:
            args.append(arg)
    if not args:
        print(__doc__)
        return 1

    P.check()
    for arg in args:
        path = Path(arg)
        if not path.exists():
            raise SystemExit(f"missing file: {path}")
        process(path, write)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
