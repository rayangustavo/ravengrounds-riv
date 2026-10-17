# ADR-0004: Output card as the canonical run result

- **Status:** Accepted
- **Date:** 2026-10-16

## Context

In RIV, the game writes an *output card* — a JSON string — into `riv->outcard`.
When a replay is submitted on-chain, the Cartesi Rollup re-runs the cartridge
and produces a **notice** containing this card. That notice is the only
trustworthy statement about a run. It is also the data that a future NFT mint
will turn into token metadata.

Therefore the output card's schema is a public interface: changing it is a
breaking change for anything that consumes run results (tournaments, mints,
leaderboards).

## Decision

The cartridge writes an output card with the following shape (emitted with
`riv_snprintf` into `riv->outcard`, prefixed `JSON`):

```json
JSON{
  "game": "ravengrounds",
  "version": "0.1.0",
  "run": {
    "seed": "<hex>",
    "class": "<id or name>",
    "race": "<id or name>",
    "final_round": 12,
    "result": "victory"
  },
  "build": {
    "skills": ["<id>", "..."],
    "equipment": ["<id>", "..."]
  }
}
```

Rules:

- The card is produced **only** by deterministic game state; it never contains
  wall-clock time, player identity, or anything not reconstructible from
  `(seed, inputs)`.
- Fields are added, never repurposed. Removals/renames require a new ADR and a
  version bump.
- `phase`, `frames` and `screen` are development/diagnostic fields kept from
  the Phase 0 minimal card; consumers should key on `run`/`build`.

Conventions fixed when the `run`/`build` sections landed (Phase 5):

- `run.seed` is the canonical lowercase hex form written by
  `rg_run_seed_format`, e.g. `"0x524156454e465245"`. It is read from the RIV
  **input card** (`riv->incard`), not a game-parameters field — libriv exposes
  none, and the input card is what a replay re-submits.
- `run.class` is `null` while the player is still a Novice (no class drafted).
- `build.equipment` entries are `"<Slot>:<variant>"`, e.g. `"Weapon:3"`.
  Procedurally generated armour has no stable id, so the slot name plus the
  generator's variant index is the deterministic identifier.
- `build.skills` entries are the skill ids as decimal strings.

## Consequences

- Consumers can rely on a stable result contract before the game is finished.
- The mint is a pure function of a verified notice — no server, no oracle.
- Any schema change is visible and versioned, protecting integrators.
