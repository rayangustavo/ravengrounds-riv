"""Build assets/art/palette.png — the indexed PNG riv_load_palette reads.

The file only needs a valid PLTE chunk: libriv ignores the pixel data and
assigns each PLTE entry, in order, to palette indices starting at
START_COL (2). Pixels are written referencing every entry so no PNG
encoder may trim the palette.

Usage:  python3 tools/make_palette.py
"""

import struct
import sys
from pathlib import Path

from PIL import Image

import rg_palette as P

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_PATH = REPO_ROOT / "assets" / "art" / "palette.png"


def read_plte_chunk(png_path):
    """Return (n_entries, rgb_triples) from a PNG file's PLTE chunk."""
    data = png_path.read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"{png_path}: not a PNG"
    offset = 8
    while offset < len(data):
        (length,) = struct.unpack(">I", data[offset : offset + 4])
        chunk_type = data[offset + 4 : offset + 8]
        if chunk_type == b"PLTE":
            payload = data[offset + 8 : offset + 8 + length]
            assert length % 3 == 0, "PLTE length is not a multiple of 3"
            triples = [tuple(payload[i : i + 3]) for i in range(0, length, 3)]
            return len(triples), triples
        offset += 12 + length
    raise AssertionError(f"{png_path}: no PLTE chunk (must be an indexed PNG)")


def main():
    P.check()

    entries = [P.hex_to_rgb(hex_str) for _, _, hex_str in P.RG_COLORS]
    assert len(entries) == 30

    # 30x1 indexed image; every pixel references a distinct entry so that no
    # encoder trims the palette down to the "used" subset.
    image = Image.new("P", (len(entries), 1))
    image.putdata(list(range(len(entries))))
    flat = [channel for triple in entries for channel in triple]
    image.putpalette(flat + [0] * (768 - len(flat)))
    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    image.save(OUT_PATH)

    # Verify what actually landed on disk, byte for byte.
    n_entries, triples = read_plte_chunk(OUT_PATH)
    assert n_entries >= 30, f"PLTE trimmed to {n_entries} entries"
    assert triples[:30] == entries, "PLTE bytes differ from the source of truth"
    assert all(t == (0, 0, 0) for t in triples[30:]), "unexpected non-zero padding"

    print(f"wrote {OUT_PATH.relative_to(REPO_ROOT)} ({n_entries} PLTE entries)")
    print(f"load: riv_load_palette(\"palette.png\", {P.START_COL}) -> indices "
          f"{P.START_COL}..{P.START_COL + len(entries) - 1}")
    for role, index in P.role_index_table():
        name, hex_str = next((n, h) for i, n, h in P.RG_COLORS if i == index)
        print(f"  {role:24s} -> {index:2d} {name} {hex_str}")


if __name__ == "__main__":
    sys.exit(main())
