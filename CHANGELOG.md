# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- Full C99 game architecture: `src/core` (CSV parser, database, config,
  run seed, ADR-0004 output card), `src/gameplay` (fixed-point math, PCG32 RNG,
  combat stats, status effects, damage, armour generation, skill pool/shop,
  battle simulation, full run state machine), `src/ui` (pure screen kernels,
  frame-stamped presentation FX, libriv renderer, ESC options menu), and
  `src/riv` (platform loop, input decoding, deterministic phase music & SFX).
- Balance data (`assets/data/`), 30-colour dark-fantasy palette & sprite sheets
  (`assets/art/`), and local balance dashboard (`tools/dashboard/`).
- Native unit test suite and golden regression fixtures (`tests/`).
- Repository scaffolding, MIT license, CI (clang-format, native tests,
  cartridge syntax check), and Architecture Decision Records (`docs/decisions/`).

[Unreleased]: https://github.com/rayangustavo/ravengrounds-riv/compare/main...HEAD
