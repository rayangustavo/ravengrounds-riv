# Development environment

The RIV toolchain only runs on Linux, so development happens inside **WSL2
(Ubuntu)** on a native ext4 filesystem. The pure layers (`src/core`,
`src/gameplay`) build and test with any host C compiler, so most work does not
depend on the SDK at all.

## The hybrid setup

The original Godot game (`ravengrounds-godot`) stays a Windows-native project, while
this cartridge lives and is developed on the Linux side:

| Project | Where it is developed | Tool |
| ------- | --------------------- | ---- |
| `ravengrounds-riv` (this repo) | WSL2 Ubuntu | OpenCode **inside WSL** |
| `ravengrounds-godot` (Godot original) | Windows | OpenCode Desktop on Windows |

Both see each other:

- From WSL, the Godot project is at `<reference-godot-project>`.
- From Windows, this repo is at `<repo-root>`.

Working inside WSL avoids the Windows↔WSL friction (quoting, path translation)
entirely: the agent's shell and file tools are native Linux.

## Starting work

Open a terminal, switch to the Ubuntu profile, then launch OpenCode from the
project root:

```sh
cd ~/ravengrounds-riv
opencode
```

OpenCode reads `AGENTS.md` automatically, so the session starts already aware of
the architecture, the determinism rules and the porting workflow.

## What is configured

- **Model:** `<model>` (default in `<agent-config>`).
- **MCP:** PixelLab (`api.pixellab.ai/mcp`) for the dark-fantasy art pipeline,
  authenticated with `<art-api-token>` (exported from `~/.bashrc`).
- **Auth:** (local agent auth)

## Common commands

```sh
make test     # native unit tests — fast, no SDK needed
make lint     # syntax check against the pinned libriv header
make format   # clang-format (version 23.1.3, matches CI)
make build    # cartridge build — requires the RIV SDK
```

## RIV SDK (cartridge builds)

Building a `.sqfs` needs the RIV SDK (`rivemu`, `riv-mksqfs`, `riv-opt-flags`,
`riv-strip`). It is **not installed yet**; installing it requires `sudo` (apt)
or Docker. Follow
[the upstream instructions](https://github.com/rives-io/riv#compiling-riv-emulator).
Until then, `.sqfs` builds are the only blocked step — everything else runs
natively.

## Picking up work

To continue the port, see [`handoff.md`](handoff.md): the current state and a
ready-to-paste agent kickoff prompt.
