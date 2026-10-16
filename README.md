# RAVENGROUNDS — RIV

> A verifiable dark-fantasy roguelite auto-battler, ported to run inside the
> [RIV](https://github.com/rives-io/riv) fantasy console on
> [Cartesi Rollups](https://cartesi.io).

RAVENGROUNDS was originally built in Godot. This repository is a ground-up
**reimplementation in C99** targeting the RIV platform, where the same game
binary is used both to *play* locally and to *verify* a recorded replay
on-chain — no duplicated game logic, no trusted server.

## Why a port?

RIV makes a game deterministic by construction: it runs inside the Cartesi
Machine (a deterministic RISC-V Linux emulator) in the browser via WebAssembly.
The player plays locally, the console records every input with the frame it
happened, and that compact log is the *replay*. A validator replays it on-chain
and produces a trustworthy **output card** — the seed-and-inputs contract that
can later be composed into tournaments, leaderboards, or an NFT mint of the
final build.

This is the answer to the trust problem of a fully local game: the player
cannot fabricate a result, only choose inputs that anyone can re-simulate.

## Status

Early days — **Phase 0 (scaffolding)**. The cartridges built here currently
render a title screen only. See [CHANGELOG.md](CHANGELOG.md) and
[docs/architecture.md](docs/architecture.md) for the roadmap.

## Repository layout

```
ravengrounds-riv/
├── src/
│   ├── core/        # Data layer: CSV parsing, definitions, config (pure C99)
│   ├── gameplay/    # Pure deterministic rules: stats, battle, shop (pure C99)
│   ├── riv/         # Platform layer: main loop, input, RNG, output card
│   └── ui/          # Rendering: menus, draft, shop, battle (libriv)
├── assets/
│   ├── data/        # Game balance CSVs (classes, skills, config)
│   └── art/         # Fonts, sprites and palettes
├── docs/
│   ├── architecture.md
│   └── decisions/   # Architecture Decision Records (ADRs)
└── tests/           # Native unit tests + replay-parity fixtures
```

## Building

Building a cartridge requires the RIV SDK toolchain (Linux only, or Docker).
See the [upstream instructions](https://github.com/rives-io/riv#compiling-riv-emulator).

```sh
# with the RIV SDK available on the host
make build      # produces ravengrounds.sqfs
make run        # play it
make record     # play and record ravengrounds.rivlog + .outcard
make replay     # re-simulate the recorded replay (must match the outcard)
make test       # run native unit tests (host toolchain, no RIV needed)
make format     # clang-format the sources
```

You can also drag the produced `.sqfs` into the web emulator at
<https://emulator.rives.io>.

## How it is put together

The code keeps the same layered discipline as the Godot original, so the port
is a 1:1 mapping:

| Godot (ravengrounds-godot)          | RIV (this repo)                  |
| ----------------------------- | -------------------------------- |
| `src/data/` (CSV + models)    | `src/core/`                      |
| `src/gameplay/` (pure rules)  | `src/gameplay/`                  |
| `src/app/` + `src/ui/` (HUD)  | `src/riv/` + `src/ui/`           |

The hard rule: `src/core/` and `src/gameplay/` are **pure C99** and never
include `riv.h`. All randomness flows through an explicit, seeded PRNG.
See [docs/architecture.md](docs/architecture.md).

## Contributing

Contributions are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) — commits
follow the [Conventional Commits](https://www.conventionalcommits.org/) spec.

This project is built in public: milestones are written up in
[docs/devlog](docs/devlog), and design decisions live in
[docs/decisions](docs/decisions).

## License

[MIT](LICENSE).
