#!/bin/sh
# Determinism guard for the presentation layer (ADR-0008).
#
# Re-simulates the cartridge headless to a fixed frame and prints the sha256 of
# the output card, so a purely visual change can be proven to have left the run
# untouched (INV-3). Two runs of the same cartridge must always agree; after a
# *visual-only* change the digest must also match the value recorded before it.
#
#   tools/outcard_guard.sh [frame] [cartridge] [workdir]
#
# Prints "<frame> <sha256> <bytes>". Exits non-zero when rivemu fails.
set -eu

FRAME=${1:-150}
CART=${2:-ravengrounds.sqfs}
WORK=${3:-$(mktemp -d "${TMPDIR:-/tmp}/outcard_guard.XXXXXX")}

if [ ! -f "$CART" ]; then
    echo "outcard_guard: missing cartridge $CART (run make build first)" >&2
    exit 1
fi

mkdir -p "$WORK"
CARD="$WORK/guard.outcard"

rm -f "$CARD"
rivemu -quiet -no-window -cartridge="$CART" -stop-frame="$FRAME" -save-outcard="$CARD" >/dev/null

if [ ! -f "$CARD" ]; then
    echo "outcard_guard: rivemu wrote no outcard at frame $FRAME" >&2
    exit 1
fi

BYTES=$(wc -c <"$CARD" | tr -d ' ')
HASH=$(sha256sum "$CARD" | cut -d' ' -f1)
echo "$FRAME $HASH $BYTES"
