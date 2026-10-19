"""Capture a run of consecutive frames and report what changed between them.

Development aid (ADR-0008): the animation in `src/ui` has to be provable
without eyes on the pixels. This tool re-simulates the cartridge headless to
frames N..N+K-1, then reports the number of pixels that differ between
consecutive frames and prints a coarse ASCII map of where they changed. A dead
animation reports "0" for every pair; a live one shows where it moved.

Usage:
    python3 tools/frame_strip.py START [COUNT] [--cell 8] [--cart FILE]

Examples:
    python3 tools/frame_strip.py 48 8            # 48..55, 8x8 blocks
    python3 tools/frame_strip.py 12 1 --cell 1   # one frame, full detail
"""

import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageChops

CHANGE_MARK = "#"
CLEAN_MARK = "."


def capture(frame, cartridge, workdir):
    shot = workdir / f"frame_{frame:05d}.png"
    if shot.exists():
        shot.unlink()
    cmd = [
        "rivemu",
        "-quiet",
        "-no-window",
        f"-cartridge={cartridge}",
        f"-stop-frame={frame}",
        f"-save-screenshot={shot}",
    ]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if not shot.exists():
        raise SystemExit(f"frame_strip: rivemu wrote no screenshot for frame {frame}")
    return shot


def changed_map(before, after, cell):
    width, height = before.size
    delta = ImageChops.difference(before, after)
    box = delta.getbbox()
    count = sum(1 for byte in delta.tobytes() if byte)
    rows = []
    for by in range(0, height, cell):
        row = []
        for bx in range(0, width, cell):
            tile = delta.crop((bx, by, min(bx + cell, width), min(by + cell, height)))
            row.append(CHANGE_MARK if tile.getbbox() else CLEAN_MARK)
        rows.append("".join(row))
    return count, box, rows


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("start", type=int, help="first frame to capture")
    parser.add_argument("count", type=int, nargs="?", default=6, help="how many frames")
    parser.add_argument("--cell", type=int, default=8, help="ASCII map block size")
    parser.add_argument("--cart", default="ravengrounds.sqfs")
    args = parser.parse_args(argv)

    if args.count < 2:
        raise SystemExit("frame_strip: COUNT must be at least 2 (it diffs pairs)")

    frames = [args.start + i for i in range(args.count)]
    with tempfile.TemporaryDirectory(prefix="frame_strip_", dir="/tmp") as tmp:
        workdir = Path(tmp)
        images = []
        for frame in frames:
            images.append(Image.open(capture(frame, args.cart, workdir)).convert("RGB"))

    previous = None
    for frame, image in zip(frames, images):
        if previous is None:
            print(f"frame {frame}: reference ({image.size[0]}x{image.size[1]})")
            previous = image
            continue
        count, box, rows = changed_map(previous, image, args.cell)
        area = image.size[0] * image.size[1]
        where = "no pixels changed" if box is None else f"bbox={box}"
        print(f"frame {frame - 1} -> {frame}: {count}/{area} px changed ({where})")
        for row in rows:
            print("  " + row)
        previous = image
    return 0


if __name__ == "__main__":
    sys.exit(main())
