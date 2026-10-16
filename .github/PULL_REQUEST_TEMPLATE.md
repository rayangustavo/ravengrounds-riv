# Pull request

## Summary

What does this change and why?

Closes #

## Type of change

- [ ] Bug fix
- [ ] New feature
- [ ] Documentation
- [ ] Refactor
- [ ] Build / CI

## Checklist

- [ ] Commits follow [Conventional Commits](https://www.conventionalcommits.org/) and are granular.
- [ ] `make -C tests test` passes locally.
- [ ] Sources are formatted (`make format`; clang-format 23.1.3).
- [ ] Pure layers (`src/core`, `src/gameplay`) do not include `riv.h`.
- [ ] Determinism is preserved (explicit seeded RNG, no wall-clock time).
- [ ] Tests added/updated for behaviour changes.
- [ ] Docs/ADRs updated if this is a significant or hard-to-reverse decision.
