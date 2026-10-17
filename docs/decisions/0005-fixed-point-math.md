# ADR-0005: Fixed-point (Q16.16) arithmetic for resolved gameplay values

- **Status:** Accepted
- **Date:** 2026-10-17

## Context

The cartridge re-runs on-chain to verify a replay, so a run must be a pure
function of `(seed, inputs, frame)`. Per `AGENTS.md` and
[ADR-0002](0002-use-c99.md), resolved outcomes (damage, crits, rolls) must not
use floating point: results have to be reproducible bit-for-bit on the Cartesi
RISC-V target and on any host used for tests.

The Godot original computes combat values in GDScript's 64-bit `float` (double).
The balance data itself (`classes.csv`, `skills.csv`, `game_config.csv`) is all
whole numbers, but the combat formulas introduce fractions:

- damage scales by `skill.physical * attacker.physical_power / 100`, where the
  skill value is a percentage (100 = 100%);
- defence mitigation is `1 - defense / (defense + battle_defense_divisor)`
  (the divisor is 100);
- status modifiers are exact rationals: weak `×3/4`, vulnerable `×5/4`, class
  affinity `×6/5`;
- burn/bleed also apply the mitigation formula (magic/physical respectively),
  poison is pure; HP accumulates the results across turns.

We need a representation with enough precision that handing the value to
`printf("%.f")` (the game's log/UI) matches the original, without depending on
platform floating-point behaviour.

## Decision

Resolved gameplay values use **Q16.16 fixed point** (`rg_fx_t` = `int32_t`,
16 fractional bits) from `src/gameplay/rg_fixed.[ch]`:

- Intermediates are computed in `int64_t` and rounded **once per operation**,
  half away from zero; division by zero yields 0 rather than trapping.
- Rule constants are applied as **exact rationals** through
  `rg_fx_mul_int_div` (weak 3/4, vulnerable 5/4, affinity 6/5), which is both
  cheaper and more accurate than scaling by a rounded fixed-point constant.
- Parsed CSV doubles cross into fixed point only at the load boundary
  (`rg_fx_from_double`), where the shipped whole-number data converts exactly.
- `rg_fx_to_double`/`rg_fx_round` are presentation/diagnostic boundaries only;
  they never feed a resolved outcome.
- No `libm` dependency: the cartridge link line does not pass `-lm`.

Precision is `1/65536 ≈ 1.5e-5` per operation. Range is ±32768, comfortably
above the projected peak (player HP ≈ 1.5k, damage < 300, shields ≤ 100).

## Alternatives considered

- **`double` everywhere.** Would match the original's arithmetic directly, but
  violates the determinism rule and reintroduces platform/library dependence in
  the verification path.
- **1/100 integer scaling (centi-units).** Simple and legible, but each
  operation can lose ~0.01 of precision, which can flip a `%.f` rounding at a
  boundary; Q16.16 keeps the error far below the display threshold.
- **Q32.32 in `int64_t`.** More precision and range, but doubles the state size
  and test surface for no observable benefit at these magnitudes.

## Consequences

- Combat parity is asserted against Godot fixtures with a small tolerance
  (`±0.01`), and displayed values agree after rounding.
- XOR/bit-exact reproducibility holds across hosts and the on-chain target.
- Fixed-point output is stored as integers, so the future output card can
  serialise it without loss.
- Contributors must not introduce floats into `src/gameplay` resolved paths;
  `make lint`/tests guard the pure layers.
