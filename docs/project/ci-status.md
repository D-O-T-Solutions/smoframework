# CI findings and next fixes

Reviewed **2026-11-29** while reorganizing the repository. Documentation checks and
runtime/package checks have separate results. Green docs checks establish that the
site and repository checks work; they do not establish runtime correctness.

## Core composition and portable package

Work starts from `6a71811` on 2026-12-03. Local native Windows LLVM-MinGW C++20
builds execute real production Error, kernel/bridge/dispatcher/worker-pool,
telemetry and listener-owner sources. Error (21), composition (6), health (5),
listener ownership (10) and Python embedding acceptance (4) checks pass. Debug
and Release standalone CMake/CTest builds pass all five registrations. Both
configurations also install successfully and compile/link/run the separate
package consumer (1/1 each) using installed headers/targets only. These are local component results,
not a two-node network demo, full daemon validation or a security certification.

At `e423e034590005c7558ee9af4326213038d19fbb`, the [Runtime Engine matrix](https://github.com/diofteso/smoframework/actions/runs/47047148478)
passes all six GCC 11/Clang 14 Linux and MSVC Windows Debug/Release jobs, including
five CTests, installation and an external `find_package` consumer in each job.
The same immutable archive also passes a manual native GCC 14 probe on the
maintainer's Kali machine: 11 real production translation units, the four models
and embedding acceptance, including Linux UTF-8. That probe uses no installed
CMake and makes no installed-package or full-daemon claim.

The first [full Linux run](https://github.com/diofteso/smoframework/actions/runs/47047148361)
reaches all 42 SMO entries but the new lifecycle fixture fails: consecutive
in-process CLI/daemon setup attempts duplicate global crypto-suite registration.
`d5500aa` isolates each case and identity-generation command in separate native
processes, matching actual CLI/daemon invocation, while preserving the UDP rebind
assertion before destruction. Normal exit retains sanitizer atexit checks.
At `d5500aa89b8a80edd6476e258abadeb865430016`, [full runtime
validation](https://github.com/diofteso/smoframework/actions/runs/47047951880)
passes all required jobs. Downloaded reports confirm 42 SMO + 66 upstream CTest
entries in each of seven runtime configurations, both sanitizer jobs and static
analysis included. The PQC-enabled lifecycle case passes; PQC-off explicitly
reports its TCP/UDP positive case unavailable (two cases pass, one unavailable),
rather than claiming that boundary was exercised without its required suite.
Global provider setup is still not an idempotent combined in-process
CLI/daemon API. Native Linux ↔ Windows product integration remains unproven.

### Existing TCP implementation portability

The next slice moves the existing low-level TCP, framing and endpoint sources
into `smo::tcp_transport`, shared with the daemon. A single socket seam preserves
Linux `int` handles and Windows pointer-width handles. SecureSession and domain
admission are outside this target. Socket ownership transfer, double cleanup,
native ephemeral-port traffic and independent raw-wire peers are tested.

Native Windows LLVM-MinGW Debug/Release standalone CMake builds pass both new
CTest entries, including six Python process/raw-socket checks. The fixtures pin
the existing 11-byte little-endian-x64 header, five-byte version exchange and
big-endian field prefix. The final source snapshot also passes native Kali
GCC 14 compilation, the fixture and all six Python checks. A direct native
Windows client → Kali Linux server LAN probe then passes both frames and fields
modes: each end exits zero after four fixed payloads. Both bounded servers exit;
no firewall/system changes or WSL are used. Reverse client/server roles across
the two machines were not exercised.

This manual proof uses a hash-pinned working-tree snapshot (archive SHA-256
`fbcf2866562f43640c92e92b827976631324a5a716adbbf487970fcd5c2073a8`), with
commands, per-file hashes and output retained in maintainer-local evidence.
It is not automatically evidence for subsequent edits. At
`d4fd81b792e7ae4eafbdd9506701d8bc8a5c43c6`, the expanded [native matrix](https://github.com/diofteso/smoframework/actions/runs/47110295428)
passes all six configurations, including engine/installed consumer and both TCP
entries in each. The [full Linux regression run](https://github.com/diofteso/smoframework/actions/runs/47110295307)
also passes all required jobs. Downloaded artifacts confirm 44 SMO + 66 upstream
entries in each of seven configurations, including sanitizer and PQC-off builds.
The existing PQC-off daemon positive-case limitation remains as recorded above.
Plain TCP traffic does not establish the authenticated two-node MVP or close
the [newly reproduced core wiring gaps](./core-wiring-investigation.md).

## Why so many failed runs appeared

The old workflows ran runtime, benchmark, Docker and RPM jobs on every docs push.
Docker/RPM lacked cancellation groups, and `RPM Install Test` ran after every
completed RPM workflow, including failed and cancelled builds with no artifact.
Its download step also omitted the producing workflow's run ID.

The repository foundation adds filters for known documentation-only paths,
concurrency for superseded packaging runs, and a guard that permits automatic RPM
installation tests only after a successful same-repository `main` push build.
Cross-workflow downloads now identify that producing run explicitly. Manual RPM
tests require a URL. These trigger changes are active on `main`.

Runtime CI's aggregate status now fails if a required build, sanitizer, lint or
coverage job fails, rather than showing a successful summary for failed jobs.

## Recovery evidence

The initial audit found build failures before CTest could run. Recovery has now
reached runtime tests and produced RPM artifacts. This does not yet close the
Linux milestone: required checks must pass together on one recorded commit.

| Area | Observed failure | Repair and validation |
| --- | --- | --- |
| Linux linker | Undefined Delta serialization symbols | Added `sync_backend.cpp` to `smo_core`; build and `protocol_compliance` pass in the recovery runs |
| Coverage configure | Nonexistent runtime test path | Use central `tests/CMakeLists.txt` registration; real `next_actions_model` remains enabled |
| Dependency configuration | Duplicate/unconditional liboqs fetch | One enabled wrapper at `0.16.0`; fresh coverage configure verifies disabled builds have no liboqs source/build directories |
| Formatting/static analysis | Format failures; tidy scans unintegrated files without compile commands | Applied pinned clang-format 14; tidy uses actual translation units and their headers from the compilation database. The complete required lint job passes at `dc4e64b` |
| Recovery encryption | Heap corruption for empty AES-GCM payload with nonempty AAD | Separate AAD/output lengths and provide finalization space; added empty roundtrip, altered-AAD and altered-tag regressions |
| Runtime audit | Missing successful `ContractDispatched` event | Emit after successful dispatch; preserve exact audit-event order assertions |
| Authority/certificates | Disk certificates omit signatures; rotation discards new secret; test signatures ignore keys | Persist full certificates and retain/reload the replacement secret. Real-key fixture verifies wrong-key intermediate rejection, rooted candidate paths and post-rotation signing |
| JOIN | Fixture uses unrelated issuer; registry accessor dereferences moved ownership; second enrollment uses raw key | Use matching identities and authority-signed invitations; one registry owner and one atomic enrollment. E2E asserts canonical NodeID and no duplicate record |
| RPM build | Release debuginfo extraction fails | Disable debuginfo for symbol-free Release builds; Fedora 39 and 40 artifact builds pass at `25e78d5` |
| RPM install | Unnecessary system liboqs dependency; shared-directory ownership conflicts | Remove spurious dependency, preserve modes/default shared-directory exclusions, install all named tools and use the configured service path; Fedora 39/40 install and uninstall pass |
| Docker | Shell command in distroless stage; wrong image/entrypoint and unauthenticated pulls | Prepare directories in builder; build amd64/arm64 and authenticate tests against the exact digest. Runtime version/help and three-node startup smoke pass on the amd64 runner |
| Benchmarks | Artifact hierarchy differs from executable paths | Stage binaries in one flat directory before upload; execution and legacy performance targets still need validation |

### Pinned runs

- [RPM installation at `87efa67`](https://github.com/diofteso/smoframework/actions/runs/46286249006)
  reaches the installed CLI but fails with SIGILL (exit 132) on Fedora 39/40.
  The inherited Release flags unconditionally selected the build host's CPU with
  `-march=native -mtune=native`, which is incompatible with a portable package
  contract. Release builds now use the compiler's default CPU baseline.
  [Linux CI at `6ef8284`](https://github.com/diofteso/smoframework/actions/runs/46286610009),
  [rebuilt RPMs](https://github.com/diofteso/smoframework/actions/runs/46286610022)
  and [Fedora 39/40 install tests](https://github.com/diofteso/smoframework/actions/runs/46287213731)
  pass, including the previously failing CLI help, identity commands, 18 known
  notice-copy hashes, package scope and cleanup checks. This verifies those runner
  environments, not every CPU or the exact instruction that faulted in the old binary.
- [Native platform helpers at `87efa67`](https://github.com/diofteso/smoframework/actions/runs/46285743907):
  GCC 11/Clang 14 Linux and MSVC Windows pass isolated editor/terminal/console
  behavior and native clipboard transfers between processes. Linux jobs also pass
  ASan/UBSan and no-X11 builds. This verifies the new helper boundary, not the
  full Windows runtime; see the [contract and limits](../development/platform-helpers.md).
- [RPM build at `5f7a2cf`](https://github.com/diofteso/smoframework/actions/runs/46236186124)
  and [Fedora 39/40 installation](https://github.com/diofteso/smoframework/actions/runs/46236709754):
  both distributions pass. Installed packages exclude upstream GTest/GMock/benchmark
  development artifacts; all 18 known license/notice copies match source-generated
  SHA-256 manifests. This closes the bounded LIC-04 defect, not the remaining
  provenance or selected implementation attribution gaps.
- [Recovery at `25e78d5`](https://github.com/diofteso/smoframework/actions/runs/46223116910):
  build succeeds, but CTest still fails in E2E (registry null access) and one HSM
  fixture assertion that still assumed the old mock signature length.
- [Fedora RPM build at `25e78d5`](https://github.com/diofteso/smoframework/actions/runs/46223116942):
  both package builds succeed; release signing/publishing is intentionally gated
  to explicit release triggers and was not exercised by this main push.
- [RPM install at `25e78d5`](https://github.com/diofteso/smoframework/actions/runs/46223569377):
  fails on the dependency/ownership issues listed above.
- [Runtime verification at `dc4e64b`](https://github.com/diofteso/smoframework/actions/runs/46223950653):
  all required jobs pass: Debug/Release with GCC 11 and Clang 14, both ASan+UBSan
  jobs, PQC-off coverage, clang-format/clang-tidy and the aggregate Status Check.
  This establishes the recovered Linux build/test baseline, not feature completeness.
- [Coverage artifact](https://github.com/diofteso/smoframework/actions/runs/46223950653/artifacts/15295292224):
  LCOV reports 70.2% line coverage and 74.5% function coverage for the instrumented
  PQC-off build with its configured exclusions; branch coverage was not collected.
  These percentages do not measure the PQC implementation or end-to-end mesh safety.
- [RPM install at `dc4e64b`](https://github.com/diofteso/smoframework/actions/runs/46224478027):
  Fedora 39 and 40 pass install, supported CLI help/identity commands, service
  path/enable checks, license files, uninstall and preservation of user data.
  Actual systemd service startup is not tested inside these containers.
- [Docker at `dc4e64b`](https://github.com/diofteso/smoframework/actions/runs/46223950738):
  amd64/arm64 images build and publish, but smoke jobs cannot pull the private
  image anonymously. The workflow now authenticates those jobs with read-only
  package access; the successful exact-digest rerun is recorded below.
- [Docker exact-digest retest](https://github.com/diofteso/smoframework/actions/runs/46232859232):
  version/help and three-node Compose identity/startup smoke pass on the amd64
  runner after authentication was added. It reuses the `dc4e64b` image digest
  `sha256:ed5cad2d069d9af8869de72e7987252b2bbd243202551f925525af9d3e4397b3`
  without rebuilding or publishing another image. Arm64 image construction is
  verified by the original build, not by this amd64 runtime smoke.
- [Benchmarks at `dc4e64b`](https://github.com/diofteso/smoframework/actions/runs/46223950656):
  all four executables run and upload results; the legacy comparison fails.
  It classifies `elapsed_seconds` as higher-is-better, omits nonexistent benchmark
  names, and compares against unmeasured constants. This is an open performance
  harness task, not evidence of a measured 10% runtime regression.

The historical `dc4e64b` builds enumerate 104 entries: 66 come from upstream
Google Benchmark, and 38 from SMO registrations, including three legacy stubs.
This is not evidence of 104 substantive SMO tests. Current reporting withdraws
those three stubs and validates separate SMO/upstream scopes; see the
[test guide](../development/testing.md) and current evidence below. PQC-off coverage validates a
build/test configuration; CLI paths hardcoded to the PQC suite need separate
behavior checks.

## Scoped test reporting (TST-02)

The three success-only `core`, `protocol` and `compiler` entries are retired.
The runner validates actual CTest inventory, requires the retained SMO names and
executes separate `smo`/`upstream` groups. Both groups remain failure gates.

The [initial Linux run at `1ca34ad`](https://github.com/diofteso/smoframework/actions/runs/46293740990)
correctly rejected inventory before executing tests: 37 SMO entries had labels,
but 66 dependency entries in already-created nested directories lacked them.
The first local fixture had only a dependency-root test and missed this layout.
`cmake/TestScopes.cmake` now labels the processed dependency tree recursively.
The regression fixture includes that production helper, reproduces root-only
label rejection, and verifies recursive labeling plus real upstream failure
propagation. This preserves the rejection rule rather than weakening it.

At [`c3f1cf3`](https://github.com/diofteso/smoframework/commit/c3f1cf3d8aa0e326821dc45b6f9d2617764adfa1),
all seven runtime configurations in
[Linux CI](https://github.com/diofteso/smoframework/actions/runs/46294355853)
pass: Debug/Release with GCC 11 and Clang 14, both ASan/UBSan jobs, and GCC PQC-off
coverage. Each executes **37 SMO entries + 66 upstream entries**. Downloaded
inventory/summary/JUnit reports agree on names and counts, with no failed or
skipped entries. These are CTest entries, not 37 independently verified features.
All 16 reporting-infrastructure checks pass separately on Linux and Windows,
including the nested-directory regression and both scope failure directions.
Clang-format, clang-tidy and the required aggregate CI status also pass.

The same source passes [RPM build](https://github.com/diofteso/smoframework/actions/runs/46294355832)
and [Fedora 39/40 install/uninstall checks](https://github.com/diofteso/smoframework/actions/runs/46295007039).
Compiler behavior remains unverified; removing its success-only placeholder adds
no behavior evidence. Benchmark gate validity remains TST-01. See the
[test guide](../development/testing.md) for reports, commands and limitations.

## Benchmark analysis integrity (TST-01)

The [legacy benchmark run at `c3f1cf3`](https://github.com/diofteso/smoframework/actions/runs/46294355783)
captured 112 rows across four files. Only six of the 12 intended selectors match
registrations, giving seven of the 18 requested metric values. The old comparator
ignored absent cases and compared the remaining values to invented constants.
Its `elapsed_seconds` direction was reversed, and its summary assumed all CPU
values were seconds. That failed gate does not establish a measured slowdown.

At [`9298037`](https://github.com/diofteso/smoframework/commit/929803727f34de5fdfb495cd168eccb78acd9a28),
the replacement analysis/capture checks pass all 33 tests on both
[Linux](https://github.com/diofteso/smoframework/actions/runs/46439349502/job/141919866496)
and [Windows](https://github.com/diofteso/smoframework/actions/runs/46439349502/job/141919867178).
They verify exact/just-over 10% boundaries, elapsed-time direction, time-unit
normalization, missing/ambiguous/invalid data, provenance and baseline-review
checks, signed improvements and consistent report decisions. An independent
read-only review also probed all 12 selectors and 18 metrics without finding a
material false-green path under this contract.

The four benchmark executables build with their actual compile options recorded.
[Full Linux runtime CI](https://github.com/diofteso/smoframework/actions/runs/46439349382)
also passes at that source, including Debug/Release GCC/Clang, both sanitizers,
PQC-off coverage, clang-format/tidy and the required aggregate status.
The [benchmark workflow](https://github.com/diofteso/smoframework/actions/runs/46439349502)
successfully captures all four executables: 25 TCP, 24 UDP, 34 gossip and 29
anti-entropy rows. Downloaded raw-file hashes match provenance, which identifies
the exact source/run, machine context and four benchmark compile-option sets.
All 18 contracted records remain visible: seven current metric values, six
absent selectors and 106 explicitly ungated rows. No current-provenance error
was reported.

The [comparison gate](https://github.com/diofteso/smoframework/actions/runs/46439349502/job/141934203167)
returns **exit 2: INVALID/UNAVAILABLE**, with no performance comparison verdicts,
because reviewed baseline data is absent and the intended selectors remain
incomplete. The [final summary](https://github.com/diofteso/smoframework/actions/runs/46439349502/job/141934336346)
reuses that report and exits 1, preserving the workflow failure. The red result
is expected evidence blocking, not a newly established runtime regression.
The regression threshold is still 10%; the baseline is explicitly unavailable.
Current captures are not promoted into a baseline, and the six missing selectors
are not silently renamed to unrelated simulations. TST-01 remains open for
workload validity, clocks/counters, selector decisions and reviewed baseline data.
See the [benchmark evidence policy](../development/benchmarks.md).

## Open integration limits

- `SecureSession` still has a full certificate-chain verification TODO.
- Rotation persistence spans multiple files and is not crash-atomic; reloading
  the active epoch and interrupted-rotation recovery need integration coverage.
  Software rotation is repaired; HSM signer replacement is explicitly unsupported.
- Docker Compose identity/startup smoke is not a multi-node authenticated mesh
  or a systemd service test. RPM container checks cannot establish service startup
  under a real systemd PID 1; the packaged unit still has an OpenVPN prerequisite.
- The legacy benchmark constants have been removed from active comparison.
  A reviewed measured baseline is unavailable; selector/measurement/workload
  discrepancies still block a trustworthy performance gate under TST-01.

Baseline evidence: [Linux CI](https://github.com/diofteso/smoframework/actions/runs/45005163135),
[Docker failure](https://github.com/diofteso/smoframework/actions/runs/46215100701),
[RPM artifact failure](https://github.com/diofteso/smoframework/actions/runs/46215540252).

These fixes form phase 1 of the [roadmap](./roadmap.md). Native Windows work starts
from a recovered Linux baseline and explicit platform boundaries.
