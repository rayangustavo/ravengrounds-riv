"""Render an image as a luminance ramp in the terminal.

Development aid (see tools/screenshot_ascii.py): collapses each block to its
mean perceptual luminance and prints a grey ramp, which shows composition and
contrast without needing to see the file.

Usage:
    python3 tools/preview_luma.py IMAGE [scale] [--invert]
"""

import sys
from pathlib import Path

from PIL import Image

RAMP = " .:-=+*#%@"


def luminance(r, g, b):
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def main(argv):
    args = [a for a in argv if not a.startswith("--")]
    invert = "--invert" in argv
    if not args:
        print(__doc__)
        return 1
    path = Path(args[0])
    scale = int(args[1]) if len(args) > 1 else 4

    image = Image.open(path).convert("RGB")
    width, height = image.size
    raw = image.tobytes()

    print(f"{path.name}: {width}x{height}, block {scale}x{scale}, ramp '{RAMP}'")
    for by in range(0, height, scale):
        line = []
        for bx in range(0, width, scale):
            total = 0.0
            count = 0
            for y in range(by, min(by + scale, height)):
                base = y * width * 3
                for x in range(bx, min(bx + scale, width)):
                    i = base + x * 3
                    total += luminance(raw[i], raw[i + 1], raw[i + 2])
                    count += 1
            value = total / count / 255.0
            if invert:
                value = 1.0 - value
            index = min(len(RAMP) - 1, int(value * len(RAMP)))
            line.append(RAMP[index])
        print(f"{by:3d}{''.join(line)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
