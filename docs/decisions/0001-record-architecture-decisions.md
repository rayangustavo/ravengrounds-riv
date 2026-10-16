# ADR-0001: Record architecture decisions

- **Status:** Accepted
- **Date:** 2026-10-16

## Context

This project is a from-scratch reimplementation of an existing game on a new
platform (RIV / Cartesi Rollups). Many early choices — language, display
target, determinism strategy, data format — are hard or expensive to reverse
later, and the project is built in public, so contributors need to understand
the *why* behind the structure.

## Decision

We keep Architecture Decision Records (ADRs) under `docs/decisions/`, one file
per decision, numbered sequentially (`NNNN-short-title.md`). Each ADR uses the
sections: Status, Context, Decision, Consequences. ADRs are immutable once
accepted; a later decision that supersedes one is recorded as a new ADR that
references it.

## Consequences

- Design discussions leave a durable, linkable trail for contributors.
- Reviewers can point to a specific ADR instead of re-litigating a choice.
- A small documentation overhead per significant decision.
