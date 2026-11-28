# Contributing to RAVENGROUNDS — RIV

Thanks for wanting to help! This project is built in public and small
contributions are very welcome.

## Ground rules

- Be kind. This project follows the [Code of Conduct](CODE_OF_CONDUCT.md).
- Keep the game deterministic. Anything that affects a run's outcome must be
  reproducible from `(seed, inputs)`. See [`docs/architecture.md`](docs/architecture.md).
- `src/core/` and `src/gameplay/` must stay pure C99 and must never include
  `riv.h`. All randomness goes through an explicit seeded PRNG passed in by
  the caller.
- No undeterministic sources: no `rand()`, no wall-clock time, no reading
  environment data inside the pure layers.

## Commit convention

We use [Conventional Commits](https://www.conventionalcommits.org/), with
commits kept granular (one logical change per commit):

```
feat(gameplay): add critical hit resolution
fix(core): handle CRLF in skill CSV parser
docs(decisions): record ADR-0003 on fixed-point math
test(gameplay): cover warrior round-1 battle
build: pin RIV SDK version in Makefile
ci: run native tests on the pull request
chore: bump clang-format column limit
```

Keep the subject in the imperative mood and under ~72 characters.

- **Authorship:** The repository owner is the `Author` of all commits. When a
  commit is written or co-written with AI (Antigravity / Gemini), include the
  trailer:
  `Co-authored-by: Antigravity (Gemini) <noreply@google.com>`

## Branching (Gitflow)

- `main` holds release-ready snapshots.
- `develop` is the integration branch for ongoing development.
- Open pull requests from `feature/*` branches against `develop` (never
  directly against `main`).

## Development workflow

```sh
make test      # native unit tests — fast, no RIV toolchain required
make lint      # host syntax check against the pinned libriv header
make format    # clang-format
make build     # build the cartridge (requires the RIV SDK)
make run       # play the cartridge
```

The recommended setup is described in
[`docs/development-environment.md`](docs/development-environment.md): develop
this cartridge inside WSL2.

The RIV toolchain only runs on Linux (or via Docker). Most of the pure logic
can be developed and tested on any platform thanks to the native test target.

CI enforces formatting with **clang-format 23.1.3** (installed from pip, pinned
in `.github/workflows/ci.yml`). Use the same version locally to avoid spurious
diffs: `pip install "clang-format==23.1.3"`.

## Pull requests

- Reference the issue you are fixing where one exists.
- Add or update tests for behaviour changes.
- Keep the diff focused; split unrelated work into separate PRs.
- Make sure CI is green (format check + native tests).

## Reporting bugs / requesting features

Use the GitHub issue templates. For security-sensitive issues, see
[SECURITY.md](SECURITY.md) instead of opening a public issue.
