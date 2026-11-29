# ADR 0001: Repository organization and evidence boundaries

- Status: Accepted for the repository reorganization
- Date: 2026-11-29
- Scope: Documentation, generated artifacts and contributor workflow

## Context

The project has been developed independently as a Linux CLI. Current and historical
plans are mixed, README/version/test claims disagree with source and CI, and thousands
of generated Linux build files are tracked. Development now spans Windows and Linux,
with native Windows support intended as future work.

## Decision

Keep active C++ source/include paths stable during the foundation phase. Remove
generated build trees from the index without deleting local output or rewriting
history. Group current guides, API navigation, status and roadmap by purpose under
`docs/`. Preserve previous discussions/plans under `docs/archive/` and retain stable
RFC filenames. Use source/CI evidence and explicit maturity labels for current claims.

Track dependencies and provenance in a machine-readable register, preserve upstream
license evidence, and surface unresolved questions. Publish the curated documentation
through GitHub Pages; archive source stays accessible on GitHub. Use one branch/PR
per task and a short handoff record between machines.

## Consequences

This is a repository foundation, not a Linux runtime fix, public SDK guarantee or
Windows port. Old source paths do not change. Historical build objects remain in
Git history. Archive text may contain outdated links/claims and must be interpreted
with its original context. The roadmap defines the subsequent runtime and platform gates.
