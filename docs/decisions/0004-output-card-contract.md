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
- Phase 0 writes a minimal card (`game`, `version`, `phase`, `frames`); the
  `run`/`build` sections arrive in Phase 5.

## Consequences

- Consumers can rely on a stable result contract before the game is finished.
- The mint is a pure function of a verified notice — no server, no oracle.
- Any schema change is visible and versioned, protecting integrators.
