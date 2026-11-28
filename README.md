# RAVENGROUNDS — RIV

> A verifiable dark-fantasy roguelite auto-battler built for the
> [RIV](https://github.com/rives-io/riv) fantasy console on
> [Cartesi Rollups](https://cartesi.io).

**RAVENGROUNDS — RIV** is a dark-fantasy roguelite auto-battler written in C99
for the RIV platform. The same game binary is used both to *play* locally and to
*verify* a recorded replay on-chain — no duplicated game logic, no trusted server.

## Why RIV & verifiable replays?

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

Phases 0–5 are complete: the full game loop (menu → race select → shop →
battle → class draft → game over), deterministic PRNG, presentation feedback,
and the verified output card + input-card seed are implemented and covered by
native tests. See [docs/roadmap.md](docs/roadmap.md) and
[docs/handoff.md](docs/handoff.md) for current progress.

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
└── tests/           # Native unit tests + golden regression fixtures
```

## Getting started

### 1. Clone & run native tests (any OS)

The pure layers (`src/core/`, `src/gameplay/`, and the pure UI kernels) build and
run natively without the RIV SDK. You only need `make` and a C99 compiler (`cc`
or `gcc`):

```sh
git clone https://github.com/rayangustavo/ravengrounds-riv.git
cd ravengrounds-riv
make test       # run native unit tests
```

Optional host checks:

```sh
make lint       # syntax-check cartridge sources against pinned riv.h (needs gcc + curl)
make format     # format sources (CI uses clang-format 23.1.3)
```

### 2. Build & play the cartridge (Linux / WSL2)

Building and running the `.sqfs` cartridge requires the RIV SDK toolchain on
**Linux** (native or WSL2 on Windows; see
[docs/development-environment.md](docs/development-environment.md)). The quickest
setup uses the upstream prebuilt release (no `sudo` or Docker needed):

```sh
mkdir -p ~/.local/bin ~/.local/share/riv
curl -fsSL -o ~/.local/bin/rivemu \
  https://github.com/rives-io/riv/releases/download/v0.3-rc16/rivemu-linux-amd64
chmod +x ~/.local/bin/rivemu
curl -fsSL -o ~/.local/share/riv/rivos-sdk.ext2 \
  https://github.com/rives-io/riv/releases/download/v0.3-rc16/rivos-sdk.ext2
export RIVEMU_SDK="$HOME/.local/share/riv/rivos-sdk.ext2"
```

*(Make sure `~/.local/bin` is on your `PATH`, and add `export RIVEMU_SDK=...` to
your shell profile to persist it. Alternatively, build the SDK from source via
the [upstream instructions](https://github.com/rives-io/riv#compiling-riv-emulator).)*

Then build and run:

```sh
make build      # produces ravengrounds.sqfs
make run        # play it
make record     # play and record ravengrounds.rivlog + .outcard
make replay     # re-simulate the recorded replay (must match the outcard)
```

You can also drag the produced `.sqfs` into the web emulator at
<https://emulator.rives.io>.

## How it is put together

The codebase is organised into four strict layers:

| Layer           | Responsibility                                      |
| --------------- | --------------------------------------------------- |
| `src/core/`     | Pure C99 CSV parsing, definitions, config, outcard  |
| `src/gameplay/` | Pure C99 deterministic rules: stats, battle, shop   |
| `src/riv/`      | Platform layer: frame loop, input, seed, outcard IO |
| `src/ui/`       | Pure screen kernels and libriv software renderer    |

The hard rule: `src/core/` and `src/gameplay/` are **pure C99** and never
include `riv.h`. All randomness flows through an explicit, seeded PRNG.
See [docs/architecture.md](docs/architecture.md).

## Contributing

Contributions are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) — commits
follow the [Conventional Commits](https://www.conventionalcommits.org/) spec.

Design decisions live in [docs/decisions](docs/decisions).

## License

[MIT](LICENSE).
