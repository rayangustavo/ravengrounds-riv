# Balance dashboard

`tools/dashboard/` holds a small local admin tool for iterating on game
balance and play-testing without editing CSVs by hand. It is a **development
tool**: it is not part of the cartridge, is not built into the `.sqfs`, and the
game never knows it exists.

## Why this does not threaten determinism

A run must be a pure function of `(seed, inputs, frame)` — see AGENTS.md,
section 5. The dashboard is safe because of *where* it acts:

- It edits the balance CSVs in `assets/data`, which `riv-mksqfs` packs **into**
  the cartridge at build time. Balance is therefore an *input* to the
  deterministic function, exactly as it is in the Godot original, which also
  keeps its balance in `data/*.csv`.
- It never injects anything while the game runs. No environment variable read
  in the frame loop, no hot reload, no memory poke. Those *would* break
  replay verification, because the re-simulation would not see the same value.

So an edit produces a **new cartridge**, and each cartridge stays fully
deterministic and verifiable. A replay recorded against one build will diverge
if replayed against another, which is the correct behaviour.

## Running it

```sh
make dashboard          # -> http://127.0.0.1:8787
```

It binds to loopback only, and it refuses to write anywhere but the three known
balance files. It needs `rivemu` and the SDK image for the build/simulate
actions (see `docs/development-environment.md`); the editing tabs work without
them.

## What it does

| Panel | Behaviour |
| ----- | --------- |
| Config / Classes / Skills | Editable tables over the raw CSV cells, header line preserved |
| Save | Validates, then writes |
| Revert all | Restores the snapshot taken when the server started |
| Build | `make build` |
| Play | Launches `rivemu` with a window |
| Run headless | Fixes a seed, runs `rivemu -no-window -stop-frame`, prints the output card and the machine hash |

The headless run is the useful part for balance work: fix a seed, change one
number, run again and compare — instead of playing the same fight by hand.

Build, Play and Revert print their output into the log under the Cartridge
panel, so a failure shows the actual compiler or emulator message rather than a
generic error. A GET to any of those endpoints is answered with 405 and a note
that the endpoint is POST-only.

## The C parser is the validator and the oracle

`tools/dashboard/db_dump.c` links the real `src/core` parser and prints the
parsed database as JSON. The dashboard shows *those* values, not a JavaScript
re-parse, so it can never display a number the game would read differently.

The same binary gates every save: a candidate file is written to a temporary
path, parsed by `db_dump`, and only swapped into place if the cartridge's own
parser accepts it. A file the game would reject is never persisted.

Because `rg_csv.c` splits on bare commas and has no quoting, a cell containing
`,`, `#`, `"` or a newline cannot be represented and is rejected with an
explanation.

## Notes

- Whole numbers keep the file's `100.0` convention, so a slider drag does not
  rewrite every line and pollute the diff.
- Re-packing after a data-only change takes well under a second; the RISC-V gcc
  step only runs when a source file changed.
- Build artifacts (`db_dump`, `.backup/`) are gitignored.
