# Delivery roadmap

Active plan as of **2026-11-29**, targeting **v0.1.0-alpha.1** for the first
validated Linux two-node milestone. This is a planned release, not an available
artifact. Historical `v0.0.2` is unusable and withdrawn from recommended use.
Before further feature work, follow the [consistency audit and gap register](./quality-audit.md)
to reconcile licensing, architecture, RFCs, implementation, tests and current guides.
This work order follows [ADR 0002](../decisions/0002-consistency-safety-and-verification.md).
This replaces historical sprint lists as the
starting point for work. Items below are planned unless evidence explicitly says
otherwise. Keep changes small enough to review and hand off between machines.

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

## Phase 1.5: Demonstrate a usable Linux mesh

Before broad portability work, establish one small workflow a developer can run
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

Exit: a repeatable two-process Linux integration test in CI plus a matching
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
| Terminal/clipboard | `cmd/`, `third_party/readline/`, `third_party/clipboard/` | Console input/output and clipboard implementations with recorded provenance |
| Build/packaging | `cmake/CompilerOptions.cmake`, BLAKE3 CMake, systemd/CPack rules | Compiler-specific flags, platform-specific sources/install rules |

Write an RFC for the platform module and its ownership before introducing it.
For each seam, add behavior tests around error translation and resource cleanup;
run existing Linux checks before moving to the next seam.

Exit: core interfaces no longer require POSIX handles, and OS-specific code is
selected explicitly by the build. No claim of native Windows support yet.

## Phase 3: Native Windows development

Choose and record one initial Windows toolchain after dependency compatibility is
checked (MSVC or clang-cl; this is not decided by this reorganization).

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
