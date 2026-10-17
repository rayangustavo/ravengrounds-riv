# ADR-0006: Run determinism — explicit seeds and the integer `randf` coin

- **Status:** Accepted
- **Date:** 2026-10-17

## Context

The run layer (`rg_game_run`) is the first piece of `src/gameplay` that drives a
whole session: it owns the player, enemy, skill pool and shop, and it is the only
place that consumes the RNG for *choices* (as opposed to entity/armour
generation). A run must stay a pure function of `(seed, inputs, frame)` so the
same cartridge binary can replay on-chain and be verified.

Two things in the original `GameRun` put that at risk:

- **Seeding.** `GameRun.start_new_run` calls `rng.randomize()` unless an explicit
  seed is supplied. A wall-clock seed makes the run unreproducible.
- **The draft coin.** `roll_class_draft_choices` gives the most-cast class a 50%
  chance via `randf() < 0.5`. "Use a float `< 0.5`" or "take the top bit of one
  raw draw" are both tempting, and the second is subtly wrong.

Godot's `RandomPCG::randf()` is *not* one `rand()` call:

```cpp
uint32_t proto = rand();
if (proto == 0) return 0.0f;                 // one draw
return ldexpf((float)(rand() | 0x80000001),  // second draw
              -32 - CLZ32(proto));
```

It consumes **two** 32-bit draws (one in the `proto == 0` short-circuit), so any
rule that consumes a different number of draws desynchronises every later draw in
the run — which is exactly what the draft roll does.

## Decision

- **Seeds are always explicit.** `rg_game_run_start` takes a `uint64_t seed` and
  seeds the run's PCG32 with it; there is no `randomize()` path. The RIV platform
  layer derives the seed from game parameters (Phase 5); the pure layer never
  reaches for wall-clock or environment data.
- **The run owns its state by value.** `rg_game_run_t` embeds the player, enemy,
  pool and shop, and wires the shop's pointers to them once at start, so a run
  must be started in place and never copied afterwards.
- **`rg_rng_coin` mirrors `randf() < 0.5` exactly, in integers.** It consumes the
  same draws (two, or one when the first is zero) and reduces the comparison to a
  test on the leading-zero count of the first draw:

  - `proto == 0` → below 0.5 (consumes one draw);
  - `CLZ32(proto) >= 2` → always below 0.5;
  - `CLZ32(proto) == 1` → below 0.5 unless the second draw rounds up to `2^32`;
  - `CLZ32(proto) == 0` → never below 0.5.

  No floating point enters the decision.

## Alternatives considered

- **Top bit of a single raw draw.** Correct as a *value* ~50% of the time, but
  consumes one draw instead of two, so the run stream diverges from Godot from
  the first coin onward. The `randf` fixture (which pairs each coin with the next
  `randi()`) fails immediately; it exists to catch exactly this.
- **Use `double`/`float` for the coin.** Would match `randf()` trivially but
  violates the no-floating-point rule for resolved outcomes (ADR-0005) and
  reintroduces platform-dependent behaviour.
- **Keep `randomize()` as a fallback.** Convenient for a standalone build, but it
  makes a run unreproducible, breaking on-chain verification. The seed is a
  caller responsibility instead.

## Consequences

- Draft choices (and anything else that draws a coin) stay bit-aligned with the
  Godot original.
- `rg_rng_coin` is anchored by the `randf` golden fixture — both the boolean and
  the draw count — and additionally unit-tested for the one-draw
  `proto == 0` branch.
- Contributors must never seed a run from anything but provided data, and must
  not copy a started `rg_game_run_t`.
