# Development environment

The RIV toolchain only runs on Linux, so development happens inside **WSL2
(Ubuntu)** on a native ext4 filesystem. The pure layers (`src/core`,
`src/gameplay`) build and test with any host C compiler, so most work does not
depend on the SDK at all.

## Workspace layout

`ravengrounds-riv` lives and is developed inside WSL2 Ubuntu (native ext4) so
the agent's shell, compiler, and RIV SDK tools run natively on Linux without
Windows↔WSL path translation friction.

## Starting work

Open a terminal, switch to the Ubuntu profile, then launch OpenCode from the
project root:

```sh
cd ~/ravengrounds-riv
opencode
```

OpenCode reads `AGENTS.md` automatically, so the session starts already aware of
the architecture, the determinism rules and the development workflow.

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

Building a `.sqfs` needs the RIV SDK tools (`rivemu`, `riv-mksqfs`,
`riv-opt-flags`, `riv-strip`). The quickest install is the upstream prebuilt
release — no `sudo` and no Docker:

```sh
mkdir -p ~/.local/bin ~/.local/share/riv
curl -fsSL -o ~/.local/bin/rivemu \
  https://github.com/rives-io/riv/releases/download/v0.3-rc16/rivemu-linux-amd64
chmod +x ~/.local/bin/rivemu
curl -fsSL -o ~/.local/share/riv/rivos-sdk.ext2 \
  https://github.com/rives-io/riv/releases/download/v0.3-rc16/rivos-sdk.ext2
echo 'export RIVEMU_SDK="$HOME/.local/share/riv/rivos-sdk.ext2"' >> ~/.bashrc
```

`rivemu` embeds the kernel, so the rootfs image is the only separate download
(it is ~500 MB). `rivemu -sdk` reads `RIVEMU_SDK` when set and otherwise looks
for `rivos-sdk.ext2` in the current directory, which is what the Makefile's
`RIVEMU_EXEC` relies on.

With that in place `make build`, `make run`, `make record` and `make replay` all
work; the toolchain runs inside the SDK image. `make lint` still only
syntax-checks against the pinned header and needs none of this.

## Picking up work

To continue development, see [`handoff.md`](handoff.md): the current state and a
ready-to-paste agent kickoff prompt.
