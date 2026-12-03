# Changelog

Published releases and unreleased development are kept separate. See the
[history reconstruction](docs/project/timeline.md) and
[versioning policy](docs/project/versioning.md) for evidence and release rules.

## Unreleased

Planned next milestone: **v0.1.0-alpha.1**, subject to two-node integration,
version alignment and release gates. No new tag or usable package is published.

### Core composition and native library boundary — 2026-12-03

- Withdraw the synthetic `local/test/test` success record from synchronous
  execution. Verify one real single-contract invocation produces one correlated
  output record and repeated invocations retain distinct execution IDs, including
  an installed-package consumer. Other wiring/outcome gaps remain tracked.
- Record completed business-failure values as errors in output aggregation,
  matching the existing returned RuntimeResult and preserving its business text.
  Retain the ordinary Result-error early-return behavior; broader status handling
  remains an open contract rather than being inferred from this correction.
- Link the observability adapter to the actual telemetry/foundation leaf rather
  than the daemon/domain archives. Add an isolated production consumer and Linux
  component CI; the BLAKE3-provider cycle and trace-production bridge remain open.
- Retire the two incompatible unused top-level Runtime facades and their orphan
  executor/sandbox objects. Keep the actual worker pool and explicitly deferred
  interface placeholders. This removes pre-alpha source/archive symbols;
  consumers must rebuild and migrate to the canonical execution boundary.

- Replace the daemon's duplicate execution graph with one RuntimeKernelService;
  retain the borrowed constructor for custom plan resolvers.
- Separate foundation, telemetry, runtime engine and listener ownership into
  reusable build targets with an experimental installed CMake package and real
  consumer. Add native Linux/Windows package verification CI.
- Add explicit partial-start listener cleanup and idempotent daemon shutdown,
  characterized by resource tests. Full daemon Linux regression CI is required.
- Return structured health JSON with healthy/unhealthy HTTP status; preserve the
  legacy in-process health text API. Remote OTLP delivery remains unverified.
- Remove Error's fmt/POSIX dependency and normalize its 4-byte ErrorCode bitfield
  storage. Pre-alpha C++ consumers must rebuild; no stable binary ABI is promised.
- Require the first MVP to run natively across Linux and Windows. Portable local
  embedding is an intermediate step, not a demonstrated two-node product.
- Port the existing low-level TCP implementation through one socket seam and
  one shared target. Preserve frame/version bytes, retain Linux descriptor
  compatibility, and add native ownership, wire and process tests. SecureSession
  and full-daemon Windows portability remain separate work.

### Test reporting integrity — 2026-11-30

- Extract benchmark analysis with a fixed 10% threshold, explicit units/direction,
  complete selected-input validation and shared structured reports. Remove
  invented baseline constants; keep the gate unavailable until reviewed measured
  evidence exists. Record machine/build/raw-file provenance without approving a
  baseline. Measurement/workload corrections remain open under TST-01.

- Withdraw three success-only placeholder entries (`core`, `protocol`, `compiler`)
  and their source files. Compiler behavior remains unverified.
- Validate actual CTest inventory against required SMO registrations and ownership
  labels; run SMO and dependency scopes separately without hiding either failure.
- Preserve dependency self-tests, publish separate CI reports and verify reporting
  rejection/failure paths on Linux and Windows. See the
  [test guide](docs/development/testing.md) and [CI evidence](docs/project/ci-status.md).

### Responsive documentation — 2026-11-30

- Contain wide navigation, tables and code inside their own scrollable areas;
  support mouse dragging/wheel scrolling, native touch/trackpad scrolling and keyboard access
  while hiding horizontal scrollbars. Keep dropdowns and ordinary link clicks usable.
- Remove the theme's minimum body width so narrow viewports retain the page layout.

### Organization identity — 2026-11-29

- Use `diofteso/smoframework` and `https://diofteso.github.io/smoframework/`
  for current repository, documentation, reporting and package links.
- Identify the organization as DiOfTeSo (Distributed Offensive Technology
  Solutions). Preserve existing copyright holders and archived source documents.
- Recognize both former and current repository URLs when rendering archived
  Markdown into the documentation library.

### Consistency and verification audit — 2026-11-29

- Replace the two unclear-origin clipboard/readline helpers with newly authored
  project modules under `tooling/platform`; retain the historical provenance trace.
  Add native Linux/Windows component tests and integrate the line editor into both
  CLI targets. Native CI evidence is tracked in the platform helper guide.
- Verify the bounded RPM scope/notice-hash repair on Fedora 39 and 40 at `5f7a2cf`.
- Verify the hosted runner's preinstalled Docker Compose instead of attempting
  to reinstall a package after that runner removed its Docker apt repository.
- Record the maintainer's priority in ADR 0002: control, consistency, safety and
  verification precede further feature growth.
- Complete a bounded read-only review of licensing/provenance, architecture/API
  and selected RFC requirements; record the observed composition and evidence limits.
- Consolidate a gap register with ownership and closure criteria, connect it to
  contributor/RFC/handoff workflows, and distinguish private security triage from
  public conformance findings. No runtime refactor or feature completion is claimed.

### Linux baseline recovery — 2026-11-29

- Restore Delta serialization linkage and central runtime-test registration.
- Gate a single liboqs declaration with `WITH_PQC`; verify disabled dependency
  directories in coverage CI without changing the enabled crypto selection.
- Apply the pinned clang-format 14 and run clang-tidy against built translation
  units and their headers rather than incomplete, unintegrated source files.
- Fix AES-GCM empty-payload handling with authenticated metadata; add tampering
  and roundtrip regressions. Restore successful contract-dispatch audit events.
- Preserve certificate signatures in storage and the replacement private key
  across software authority rotation; verify intermediate paths reach the root.
- Use real-key signatures in authority fixtures and authenticated E2E invitations;
  correct registry ownership and remove duplicate JOIN enrollment.
- Repair Release RPM generation and benchmark executable artifact paths; package
  project/third-party notices and test the exact Docker image produced by a run.
- Keep runtime, installation, container and performance validation separate in
  the [CI evidence](docs/project/ci-status.md). No release/tag is declared here.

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

Required Linux runtime CI now passes at `dc4e64b`; performance validation
and cross-process integration remain open. The three latest WASM `.cpp` files have missing
headers and no CMake integration in the audited snapshot. No new release or tag
is declared by this changelog.

## v0.0.2 — 2026-07-29

- **Withdrawn from recommended use on 2026-11-29:** the maintainer confirms this
  release is unusable. The GitHub entry carries a prominent warning and is removed
  from stable/latest selection; its original tag/commit remain for traceability.
- Tag target: [`928aea4`](https://github.com/diofteso/smoframework/commit/928aea4157aa2342ec13abff422bd1493774ccf4).
- [Published release](https://github.com/diofteso/smoframework/releases/tag/v0.0.2).
- Release notes reported lint/test and DEB/TGZ packaging results at that time.
  Those historical results do not establish the current development baseline.

## v0.0.1-rc — 2026-07-20

- Annotated tag target: [`edce51b`](https://github.com/diofteso/smoframework/commit/edce51bc37e8dbc34da0552d44d92f23e505a292).
- A release-candidate tag exists; it is not treated as a later stable release.
