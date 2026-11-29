# Changelog

Published releases and unreleased development are kept separate. See the
[history reconstruction](docs/project/timeline.md) and
[versioning policy](docs/project/versioning.md) for evidence and release rules.

## Unreleased

### Repository foundation — 2026-11-29

- Reorganize current developer/API docs, roadmap and historical material.
- Remove generated build trees and obsolete root pointers from active source layout.
- Add GitHub Pages documentation, dependency/license records, funding information
  and a direct-on-main workflow for the maintainer's Windows/Linux machines.
- Repair CI trigger/cancellation behavior and aggregate failure reporting.
- Publish every repository Markdown document in a categorized, searchable library;
  automatically rebuild and check links on every push to main.
- Add Issue/Discussion forms and a private-GitHub-only security reporting policy
  with no response or remediation SLA.
- Use the original logo in an animated mesh, expand author/company credits,
  improve donation visibility and remove the unavailable Patreon channel.

### Development since v0.0.2

The source baseline `ac67a0b` contains **94 commits after the v0.0.2 tag**. Commit
messages mention v0.0.3 through v0.0.8, sometimes reusing numbers for different
workstreams. Those are development labels, not published releases.

Work recorded in that history includes deployment/network command paths, recovery,
packet authentication/replay wiring, runtime decomposition, NAT traversal,
observability/packaging, session/service wiring, federation/channels, async execution,
governance/key handling and initial WASM files. The
[timeline](docs/project/timeline.md) links the individual commits and separates these
records from current integration evidence.

Current runtime CI is failing. The three latest WASM `.cpp` files have missing
headers and no CMake integration in the audited snapshot. No new release or tag
is declared by this changelog.

## v0.0.2 — 2026-07-29

- Tag target: [`928aea4`](https://github.com/D-O-T-Solutions/smoframework/commit/928aea4157aa2342ec13abff422bd1493774ccf4).
- [Published release](https://github.com/D-O-T-Solutions/smoframework/releases/tag/v0.0.2).
- Release notes reported lint/test and DEB/TGZ packaging results at that time.
  Those historical results do not establish the current development baseline.

## v0.0.1-rc — 2026-07-20

- Annotated tag target: [`edce51b`](https://github.com/D-O-T-Solutions/smoframework/commit/edce51bc37e8dbc34da0552d44d92f23e505a292).
- A release-candidate tag exists; it is not treated as a later stable release.
