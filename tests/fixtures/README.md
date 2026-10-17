# Golden parity fixtures

Machine-readable fixtures generated from the **Godot original**
(`<reference-godot-project>`), which is the source of truth for game rules.
Native tests replay them against the C port to prove 1:1 behaviour.

## Regenerating

```sh
tests/fixtures/generate.sh [section ...]     # default: rng
```

Requirements:

- the Godot 4.3 binary (`GODOT=...` to override the default path);
- the project (`PROJECT=...` to override), **never modified** by this script.

Godot runs as a Windows binary through WSL interop, so paths must be translated
with `wslpath -w`. A plain `<windows-drive>/...` argument is *not* understood by the
Windows process — hence the wrapper (the command quoted in older notes fails
with "Invalid project path").

The generator (`gen_fixtures.gd`) lives in this repository and is loaded from
outside the Godot project via an absolute UNC path; it prints rows between
`---RG-FIXTURE-BEGIN---/---RG-FIXTURE-END---` markers so the wrapper can discard
Godot's banner.

## Files

| File | Section | Contents |
| ---- | ------- | -------- |
| `rng_stream.csv` | `rng` | `randi()` / `randi_range()` streams per seed — anchors the PCG parity of `rg_rng`. |

Fixture rows are CSV, may start with `#` comments, and are read by tests with
`tests/rg_fixture.h` (streaming, no row cap, unlike `rg_csv`).
