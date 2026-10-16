# Security Policy

## Reporting a vulnerability

Please **do not** open a public issue for security-sensitive problems.

Instead, use GitHub's private vulnerability reporting:

1. Go to the **Security** tab of this repository.
2. Click **Report a vulnerability**.
3. Describe the issue, the impact, and — if you can — a minimal reproduction.

We aim to acknowledge reports within a few days and will keep you updated on
the fix and disclosure timeline.

## Scope

Things we especially want to hear about:

- Any way a recorded replay could be made to produce a *different* result on
  the verification backend than it did locally (a determinism break).
- Any input that could escape the RIV sandbox or break the on-chain
  verification assumptions.

## A note on on-chain trust

This project relies on the RIV/Cartesi verification model. A replay proves that
a run follows the game rules for the given inputs; it does **not** by itself
prevent replay theft or automated play. Those must be handled at the
application layer (e.g. commit-reveal and tournament design), as documented by
the RIV project.
