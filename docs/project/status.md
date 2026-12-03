# Project status

Updated **2026-12-03**. The original audit used
[`ac67a0b`](https://github.com/diofteso/smoframework/commit/ac67a0bcb782e149e130c3b26dcec5165fd233ae);
subsequent verified runs and source SHAs are kept in [CI evidence](./ci-status.md).
Core work starts from `6a71811`; the execution/listener ownership slice now passes
full Linux CI at `d5500aa`. The subsequent TCP port is undergoing its own checks.
Do not confuse component checks with product validation.

Recovery work after that audit is recorded in [CI evidence](./ci-status.md).
The full required Linux CI passes at `d5500aa`, including Debug/Release tests with
GCC 11 and Clang 14, both sanitizer jobs, PQC-off coverage and static analysis.
RPM build/install/uninstall pass on Fedora 39 and 40. Docker version/help and
three-node identity/startup smoke also pass using the built `9298037` image with
the corrected authentication workflow. The legacy performance harness remains
an open gate. This progress
does not establish Windows support or a new release.

## What SMO is today

SMO is a **pre-alpha Linux CLI project** for exploring capability-scoped operations in mesh
environments. The repository contains CLI applications, C++ runtime/protocol
libraries, cryptographic providers, storage, compiler work, and tests. It is still
under development. The extracted embedded runtime passes local native Windows
LLVM-MinGW checks and six GCC/Clang Linux and MSVC Windows configurations with
installed-package consumers. Plain TCP also passes a direct Windows-to-Kali
LAN probe. The full daemon remains Linux-only. The first product MVP now
requires a real native Linux ↔ Windows operation; WSL is excluded. This has not
yet been demonstrated. Follow the [core workstream](./roadmap.md#core-refactor-workstream).

## Version and validation evidence

| Evidence | Observed value | Meaning |
| --- | --- | --- |
| Historical GitHub release | `v0.0.2`, 2026-07-29; withdrawn 2026-11-29 | Unusable per maintainer; retained for history, no usable replacement published |
| Current development / planned milestone | `main / Unreleased` → `v0.1.0-alpha.1` | Planned alpha after integration/release gates; no new tag created |
| Root `CMakeLists.txt` | `project(smo VERSION 0.0.5)` | Packaging/build metadata |
| Original audit commit | `ac67a0b`, 2026-10-01 | Message: `feat(v0.0.8-W4): Solution 1 - Local Memory Definition & Export` |
| Core ownership Linux CI | [CI run 47047951880](https://github.com/diofteso/smoframework/actions/runs/47047951880), `d5500aa` | Required build/test, sanitizer, coverage and lint checks pass; later transport changes require a new run |
| Runtime test inventory | Scope manifest requires 44 SMO entries after the core/transport slices | Includes seven new registrations; actual execution must be checked in CI, not inferred from count |
| Old README | “24/24 tests”, “v0.0.2 current” | Historical claims removed from the active entry point |

Check [Actions](https://github.com/diofteso/smoframework/actions) for results
on your exact commit. The old CI's final “Status Check” job only wrote a summary;
its success did not mean its failed dependency jobs passed.

The [CI findings](./ci-status.md) identify observed linker, test-path, Docker and
workflow-trigger failures and the next repair for each.

## Component inventory

“Source present” means implementation files exist. It does not mean the component
has passed current CI, integration, security, or portability validation.

| Area | Evidence in source | Current interpretation |
| --- | --- | --- |
| CLI | `cmd/smo`, `cmd/smo-node`, `cmd/smo-cli`, `cmd/smo-admin`, `cmd/smo-debug` | Linux command paths; `smo-debug` remains a placeholder entry point |
| Runtime | `core/runtime/engine/`, `runtime_kernel_service.*`, dispatcher/kernel/bridge | One execution owner replaces the daemon's duplicate graph; embedded package validated on Linux/Windows and full Linux regressions pass at `d5500aa` |
| Protocol/session/transport | `protocol/`, `core/session/`, `core/transport/`, `core/network/` | Implementation present; several transport files directly use POSIX sockets |
| Crypto | `providers/`, `core/crypto/`, `third_party/liboqs/CMakeLists.txt` | Classical/modern/PQC code present; not a security certification |
| Storage | `core/storage/`, `storage/` | SQLite-backed and domain-specific stores present |
| Federation | `core/federation/` | Implementation present; previous discussion checkboxes are not fresh WAN evidence |
| WASM compiler work | Three `.cpp` files added by `ac67a0b` | Required headers absent and no CMake wiring; incomplete committed integration |
| Client SDK | `sdk/client/client.h`, interface-only CMake target | `SmoClient` declarations found; no `SmoClient::` definitions found in active source |
| Plugin SDK | `sdk/plugin/plugin.h` | Abstract plugin interface present; does not establish a packaged, versioned plugin SDK |
| Windows native | Portable engine and `tooling/platform/` have native checks; full daemon still uses POSIX directly | Component support only; no full-daemon or Linux/Windows network MVP claim |

## Known gaps to carry forward

The [consistency audit and gap register](./quality-audit.md) owns the detailed
repair backlog; the [first scoped report](./audit-2026-11-29.md) records its
source/artifact evidence. The list below remains a short status summary.

- Linux core CI is recovered at the pinned commit above. Keep that matrix
  passing while closing the performance and cross-process integration gates.
- [TST-02 reporting repair](./ci-status.md#scoped-test-reporting-tst-02) is verified
  at `c3f1cf3`: success-only placeholders are withdrawn and SMO/dependency checks
  have separate validated reports. Compiler behavior remains unverified.
- The duplicate `liboqs` declaration has been removed during baseline recovery.
  The wrapper remains pinned at `0.16.0`; `WITH_PQC=OFF` now bypasses it. Fresh
  enabled/disabled Linux build/test CI now passes at `d5500aa`; this does not
  establish all CLI behavior without PQC.
- `core/transport/secure_session.cpp` contains a TODO for full certificate-chain
  verification. Historical “frozen” labels are design labels, not verification.
- Routing/contracts delta paths in `core/runtime/sync_delta_service.cpp` contain
  stubs. Do not advertise those paths as complete.
- Some vendored provenance is incomplete. See [third-party review](./third-party.md).
- RFC number `0032` has two historical documents. They retain their filenames;
  new RFCs must use unique IDs.

## What this reorganization establishes

Generated build trees are removed from the Git index; inherited local copies were
moved out of the checkout during root cleanup. Current guides, API pointers, design policy, dependency evidence,
and a delivery roadmap now have explicit homes. Historical discussions and plans
are retained in `docs/archive/`; source paths remain stable during this phase.

The next work follows [ADR 0002](../decisions/0002-consistency-safety-and-verification.md):
verify the scoped safety/conformance gaps and reconcile lifecycle/provenance
evidence. The maintainer has now prioritized the [core refactor and native
cross-platform MVP](./roadmap.md#core-refactor-workstream), including library APIs
and telemetry. Linux baseline recovery is recorded above; remaining gaps stay open.

The [history reconstruction](./timeline.md) traces 220 original commits and 94
commits after v0.0.2. It identifies missing committed WASM headers and version drift.
