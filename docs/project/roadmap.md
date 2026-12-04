# Delivery roadmap

Active plan as of **2026-12-03**, targeting **v0.1.0-alpha.1** for the first
validated native Linux ↔ Windows two-node milestone. This is a planned release, not an available
artifact. Historical `v0.0.2` is unusable and withdrawn from recommended use.
Before further feature work, follow the [consistency audit and gap register](./quality-audit.md)
to reconcile licensing, architecture, RFCs, implementation, tests and current guides.
This work order follows [ADR 0002](../decisions/0002-consistency-safety-and-verification.md).
This replaces historical sprint lists as the
starting point for work. Items below are planned unless evidence explicitly says
otherwise. Keep changes small enough to review and hand off between machines.

## Core refactor workstream

On 2026-12-03 the maintainer prioritized core consistency, a usable library API
and telemetry, and required the first MVP to connect **native Linux and native
Windows**. This supersedes the former Linux-first product milestone below.
Do not install WSL. Use existing native Windows tools and Linux CI; new build
trees, caches and dependencies on the development PC belong under `D:/LIB`.

[RFC 0045](../../RFC/0045-core-composition-and-embedding-boundaries.md) records
the proposed boundaries and compatibility limits. Its Review status does not
accept every future API or certify capability enforcement.

| Slice | Acceptance | Current evidence |
| --- | --- | --- |
| One execution graph | NodeRuntime and contract registration share one dispatcher, resolver, kernel and bridge; borrowed composition still works | Real composition tests and full Linux regressions pass at `d5500aa` |
| Owned resources | Partial initialization releases listeners before returning failure; repeated cleanup is safe | Actual daemon socket rollback passes PQC-enabled Linux CI at `d5500aa`; the PQC-off positive case is explicitly unavailable |
| Portable embedded library | Same implementation builds natively; installed `find_package` consumer executes a request and reads health/metrics without source-tree includes | At `e423e03`, six GCC/Clang Linux and MSVC Windows jobs pass, plus local LLVM-MinGW and native Kali component probes |
| Existing I/O platform seam | Retain the existing protocol while separating POSIX and Winsock handle/I/O ownership | At `d4fd81b`, native matrix/full Linux regressions pass, alongside Windows/Kali wire/resource checks and direct LAN traffic. SecureSession/domain/daemon port still open |
| Native two-node MVP | Distinct Linux/Windows identities, enrollment/session, one allowed operation through canonical core, result plus audit/metrics, repeatable cleanup | Not demonstrated; local embedding and loopback are insufficient |

Record exact source SHAs and runs in [CI evidence](./ci-status.md). API and
telemetry support levels belong in [the API guide](../api/index.md). Do not close
ARC/API/integration gaps based only on compilation. TST-01 remains open with the
fixed 10% gate; core-first work does not create a benchmark baseline.

Use the [core wiring investigation](./core-wiring-investigation.md) and its native
reproductions for the next repairs. Correct truthful output/observation first,
then dependency cycles and parallel ownership; characterize the full action path
before consolidating consumers. Keep the repair tracker in the gap register.

Future cryptographic replacement must also avoid rewriting application/runtime
logic. [AGL-01](./crypto-agility.md) records current provider/wire/persistence
coupling and distinguishes backend replacement, a new profile and live migration.
The maintainer-amended RFC 0024 retains existing profiles as a compatibility
baseline and restores extensibility. Implement its boundary before expanding profiles.
Native session portability must preserve current cryptographic/wire semantics
while the successor contract is reviewed.

[RFC 0046](../../RFC/0046-engine-integrity-and-automatic-fault-management.md)
consolidates the maintainer's engine Automatic Fault Management intent on
2026-12-04. Review its invariant/evidence, enforcement, persistence and independent
re-entry decisions before AFM implementation. It adds no production protection
claim and does not silently expand this MVP's release gates. At the maintainer's
request, further local Linux runtime testing is deferred while that machine is
off; documentation review can continue independently.

## Phase 0: Repository and documentation foundation

- [x] Clone and confirm the GitHub account (`dotlinux26`).
- [x] Separate current documentation from historical plans and discussions.
- [x] Remove tracked build trees without rewriting Git history.
- [x] Define contributor workflow, handoff format, and RFC/decision rules.
- [x] Establish source-backed status, API navigation and dependency registers.
- [x] Configure documentation checks and Pages publishing on the default branch.
- [ ] Resolve the explicitly marked third-party provenance/license questions.

Exit: a new contributor can find status, setup, component ownership by path,
interfaces, licenses and the next task without reading discussion history.

## Phase 1: Recover the Linux baseline

Core build/test baseline recovered at `dc4e64b`: all required Linux jobs pass.
Fedora 39/40 RPM build/install/uninstall and Docker runtime/startup smoke also
pass. The legacy performance harness remains open; see [CI evidence](./ci-status.md).

Recovery started with the existing CI/CD failures linked in [status](./status.md).
Keep using exact-commit evidence rather than historical “all tests pass” claims.
The [CI findings](./ci-status.md) include concrete source/build paths for the first repairs.

1. Reproduce and classify CI failures for a pinned commit; separate build, lint,
   environment, and runtime-test failures.
2. Consolidate the duplicate liboqs declarations and document the actual selected
   version. Make `WITH_PQC=OFF` avoid fetching/linking PQC libraries.
3. Establish supported compiler versions and prerequisites, then recover configure,
   build and CTest for PQC ON/OFF. Preserve negative/security tests.
4. Verify the repaired CI summary propagates required-job failures; document required checks.
5. Reconcile CMake, release notes, and tags only after a validated baseline exists.

Exit evidence: CI run URL + SHA, Linux toolchain versions, PQC matrix, actual test
summary, and known exceptions. Release version is chosen from this evidence.

## Phase 1.5: Demonstrate the native cross-platform MVP

Establish one Linux ↔ Windows workflow a developer can run natively
and another maintainer can reproduce. This is the first product milestone, not a
claim that every historical feature is complete.

1. Recover any uncommitted sources from the original Linux workstation before
   deciding whether to complete or defer the three unintegrated WASM files.
2. Document and test two distinct node identities: initialize a mesh authority,
   issue an authenticated invitation, enroll a member, establish a secure
   session, execute one allowed operation, and observe its result/audit event.
3. Preserve rejection tests for forged invitations, mismatched keys, revoked or
   stale credentials, and unauthorized operations. Do not substitute mocks for
   the complete cross-process path.
4. Exercise stop/restart and persisted state using isolated test directories.
   Record exact CLI commands and required configuration on the same SHA.
5. Review the remaining certificate-chain TODO in `SecureSession`, persisted
   epoch restoration, and crash recovery during key rotation before claiming
   a trustworthy end-to-end enrollment boundary.

Exit: a repeatable native Linux/Windows two-node integration test plus a matching
walkthrough, with explicit limitations. Docker Compose startup and identity
health checks alone do not demonstrate mesh connectivity or authorization.

## Phase 2: Isolate operating-system boundaries

Keep Linux behavior passing while extracting one boundary at a time. Avoid a bulk
move of every source file before dependencies are understood.

| Boundary | Current evidence to inspect | Planned seam |
| --- | --- | --- |
| Sockets and readiness | `core/transport/tcp_transport.cpp`, `secure_session.cpp`, `core/runtime/node_runtime.cpp` | Handle ownership, socket I/O and polling adapters; POSIX and Winsock implementations |
| Processes | `core/runtime/contracts/process_contract.cpp` | Spawn, wait, cancellation, exit status and stdio abstraction |
| Files/permissions | `core/runtime/contracts/file_contract.cpp` | Paths, permissions, atomic writes, filesystem errors |
| Entropy/time | `core/crypto/`, runtime services | Explicit OS providers; no replacement of security semantics for portability |
| Terminal/clipboard | `cmd/`, `tooling/platform/` | Newly authored helpers already have native Linux/Windows checks; full CLI portability remains open |
| Build/packaging | `cmake/CompilerOptions.cmake`, BLAKE3 CMake, systemd/CPack rules | Compiler-specific flags, platform-specific sources/install rules |

Write an RFC for the platform module and its ownership before introducing it.
For each seam, add behavior tests around error translation and resource cleanup;
run existing Linux checks before moving to the next seam.

Exit: core interfaces no longer require POSIX handles, and OS-specific code is
selected explicitly by the build. Portable component results do not establish
native Windows support for the full daemon.

## Phase 3: Native Windows development

This work now runs alongside the MVP, rather than after a Linux-only release.
The extracted engine is checked locally with existing LLVM-MinGW; its native CI
also targets MSVC. Full-daemon dependency compatibility still needs verification.

- Add a `windows-latest` CI configure/build job for a small real target, then grow
  to CLI and tests. Introduce CMake presets when the toolchains are validated.
- Implement the phase-2 seams using Winsock, Windows process APIs, filesystem and
  console behavior. Document path encoding, signals/cancellation and permissions.
- Make BLAKE3 source selection and compiler options work for the selected toolchain.
- Guard Linux-specific packaging/service installation. Define portable installation.
- Test Linux-to-Windows protocol interoperability and behavior of file/process contracts.

Exit: Windows CI build + unit tests + a CLI smoke test + Linux/Windows integration
evidence on the same commit. Only then update the support matrix to supported.

## Phase 4: Developer API and release readiness

- Choose which C++ interfaces are supported, internal or experimental; reduce
  ambiguity between `core/runtime/`, `runtime/`, `core/transport/` and `transport/`.
- Implement or withdraw the declaration-only `SmoClient` surface; document linking,
  lifecycle, cancellation, error handling and examples that actually run in CI.
- Validate CMake package exports: baseline exports binaries rather than a complete
  consumable library SDK. Do not publish a fictional `find_package` recipe.
- Add generated API reference after the public boundary is chosen; avoid treating
  every installed header as a supported API.
- Resolve vendored provenance, assemble version-specific upstream notices and
  verify source/binary packages include them.
- Turn historical claims about federation, WAN traversal, WASM and governance into
  explicit integration gates before declaring those milestones delivered.

Exit: a release can be built, used and understood from its docs with matching CI
and provenance evidence.

## Work on two machines

The maintainer develops directly on `main`, committing and pushing one completed
work chunk at a time before switching machines. The Linux machine can
investigate CI/runtime behavior; the Windows machine can edit all source, docs and
port seams. Keep separate build/cache directories for each OS and compiler.
Use `D:\LIB` for new downloads on this workstation. See [workflow](../development/workflow.md).
