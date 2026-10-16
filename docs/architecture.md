# Architecture

This document describes how the RIV port of RAVENGROUNDS is structured and,
above all, *why* — the constraints the platform imposes shape every decision.

## The platform constraint that shapes everything

A RIV game runs inside the **Cartesi Machine**, a deterministic RISC-V Linux
emulator. The very same binary:

1. runs locally in the player's browser (via WebAssembly) to *play* the game,
   recording every input with the frame it occurred; and
2. runs again on a Cartesi Rollup node to *verify* a replay and produce a
   trustworthy output card.

For those two runs to agree, the game must be a pure function of
`(seed, inputs, frame)`. Everything below exists to protect that property.

### Performance budget

The emulated CPU is roughly comparable to a 100 MHz machine, with software
rendering only. We must stay within a few million RISC-V instructions per
frame. This is why the game uses fixed-point/integer maths in the gameplay
layer and software-rendered sprites in the UI layer.

## Layers

```
        src/ui          presentation: menus, draft, shop, battle
          │             (draws with libriv, reads game state, emits intents)
          ▼
        src/riv         platform: main loop, input, seeded RNG, output card
          │
          ▼
     src/gameplay       pure rules: stats, damage, battle, shop, run
          │
          ▼
       src/core         pure data: CSV parsing, definitions, config
```

Dependencies point strictly downward. A layer may only call the layer directly
below it.

### `src/core` — data

Pure C99, no dependency on `riv.h`. Loads and validates the balance data
ported from the Godot project (`classes.csv`, `skills.csv`, `game_config.csv`)
into plain structs. Because CSV files are packed into the cartridge alongside
the binary, they are read from the cartridge filesystem.

### `src/gameplay` — rules

Pure C99, no `riv.h`, no I/O. This is the deterministic heart: stats, damage
resolution, skill pool, shop offers, armour generation and the full run state
machine. It mirrors the Godot `src/gameplay/` modules 1:1 so behaviour can be
compared against the original.

**Determinism rules:**

- All randomness comes from an explicit PRNG state passed in by the caller.
  Never call `riv_rand()` directly from this layer.
- No floating point in resolved outcomes (damage, crits, rolls). Use
  fixed-point. Floats may appear only in non-gameplay cosmetics, if at all.
- No wall-clock time, no environment access, no allocation that can fail.

### `src/riv` — platform

The only layer allowed to include `riv.h`. It owns the frame loop
(`riv_present`), decodes input into game intents, owns the seeded PRNG used to
derive run seeds, and serialises the final **output card** as JSON.

### `src/ui` — presentation

Draws everything with the libriv software renderer. Reads state, never mutates
it directly — player actions are turned into intents and fed back to
`src/gameplay`.

## Verification flow

```
player                     RIV emulator              Cartesi Rollup
  │                            │                          │
  │── play ──────────────────► │                          │
  │                            │ records inputs + frames  │
  │                            │── .rivlog + .outcard ───►│
  │                            │                          │ re-runs the binary
  │                            │                          │ with the replay
  │                            │                          │── notice (JSON) ──► on-chain
```

The output card is the bridge to the future NFT mint: it captures the final
build (class, race, skills, equipment) and the run outcome. Minting will read
the *verified* output card from the rollup notice, never the locally produced
one. Seed handling for anti-reroll (commit-reveal / VRF) and replay-theft
protection live in the application layer, not in the cartridge.

## Testing strategy

- **Pure unit tests** run natively on the host (no RIV toolchain needed)
  because `src/core` and `src/gameplay` avoid `riv.h`.
- **Replay-parity fixtures** are generated from the Godot `BattleSimulation`
  (headless, seeded) and asserted against the C port, guaranteeing the port
  reproduces the original rules exactly.
- **Cartridge smoke runs** are done manually / in CI on Linux with the SDK.

See [`tests/`](../tests) and [`docs/decisions/`](decisions).
