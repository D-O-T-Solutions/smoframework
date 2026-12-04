# Consistency audit and gap register

Active audit plan, **2026-11-29**. Initial source snapshot: `1330918`.
This follows baseline recovery; it does not certify feature completeness.
The next release target remains `v0.1.0-alpha.1`, subject to the
[roadmap](./roadmap.md) and [release policy](./versioning.md).
The maintainer's priority is recorded in
[ADR 0002](../decisions/0002-consistency-safety-and-verification.md): control,
implementation consistency, safety and verification precede further feature growth.

## What must connect

For each in-scope behavior, record this chain:

`requirement / RFC section → decision, if needed → source + build target → behavior test → CI SHA → current guide`

Design status and implementation status are independent. An accepted or frozen
RFC can still be unimplemented, partially implemented or implemented differently.
Discussion history supplies context, not completion evidence. A diagram must name
the snapshot it describes and distinguish observed edges from proposed ones.

Keep the existing documents in their established roles:

| Record | Authority |
| --- | --- |
| RFC register and decision records | Proposed/accepted contracts and why they were chosen |
| This gap register | Unresolved discrepancies, evidence and closure criteria |
| Project status | Short summary of what is verified and what remains uncertain |
| Roadmap | Ordered work and release scope, linking gaps rather than duplicating findings |
| Current guides/API pages | Behavior developers can actually use |
| Changelog/version policy | What was released, withdrawn or remains unreleased |
| Archive | Historical discussion and plans with their original claims preserved |

## Parallel audit assignments

A useful review team is one coordinator plus three independent reviewers.
The bounded first parallel review completed on snapshot `3562a12`.
Its [reviewed snapshot report](./audit-2026-11-29.md) records evidence, limits and
the first repair queue. Broader conformance and provenance audits remain open.
The coordinator owns this register; licensing reviews cover LIC, architecture
reviews cover ARC/API, RFC reviews cover RFC, and the coordinator owns INT/TST/GOV
verification and synthesis until an individual repair task is assigned.

| Reviewer | Scope | Required output |
| --- | --- | --- |
| Licensing/provenance | Project-owned files, copied code, dependencies, assets, generated files, notices in artifacts | Evidence-backed file classification; missing attribution/license records; migration plan |
| Architecture/API | Build targets, entry points, ownership, dependencies and overlapping directory trees | Diagram of observed composition; public/internal boundaries; orphan or conflicting interfaces |
| RFC conformance | Historical specification and RFC sections against actual behavior | Requirement-to-code/test matrix; contradictions, missing paths and explicit deferrals |
| Coordinator | Test quality, cross-process behavior and consistency across findings | Reproductions, deduplicated gaps, priority/scope decisions and an ordered repair queue |

The initial audit is read-only. Reviewers return findings with a pinned SHA,
source locations, expected/observed behavior, confidence, affected users and a
proposed verification step. The coordinator checks each finding against source
before recording it as confirmed. Lack of a test is recorded as missing evidence,
not automatic proof that the feature is broken.

Implementation starts after the affected contract and closure condition are
clear. Give each implementation task separate file ownership; one coordinator
reviews, commits and pushes to `main`. Independent reviewers do not simultaneously
rewrite the same module or push to the shared branch.

## Initial gaps

The [2026-12-03 core wiring investigation](./core-wiring-investigation.md)
adds three source-based architecture reviews and native output/scheduler
reproductions. It narrows repair priorities without declaring a complete audit.

The [2026-12-04 Node/mesh execution source trace](../design/mesh-execution-source-trace.md)
adds three read-only history/runtime/commit investigations. It preserves original
certificate-qualified execution intent, separates local records from agreement
domains and records unresolved ID/plan/witness mappings. Speculative R0 fields
are held pending that reconstruction; no new runtime implementation is claimed.

These entries seed the audit from existing evidence. They are not an exhaustive
assessment of the repository. Status values are `Open`, `Investigating`,
`Ready for repair`, `Verified`, or `Deferred with decision`.

| ID / status | Evidence and gap | Closure condition |
| --- | --- | --- |
| LIC-01 / Open | A text scan at the snapshot found 481 tracked C/C++ files outside `third_party/` and `docs/`; 12 contain `SPDX-License-Identifier`, none contain `SPDX-FileCopyrightText`. This measures tags only, not ownership or complete licensing information | Classify provenance first; establish valid holders/license expressions; annotate in reviewed batches and validate the chosen file-level convention |
| LIC-02 / Verified (current distribution) | Six retired helper files and their build references are removed. Fresh project modules pass [native Linux/Windows CI](https://github.com/diofteso/smoframework/actions/runs/46285743907), [full Linux integration at `6ef8284`](https://github.com/diofteso/smoframework/actions/runs/46286610009) and [Fedora 39/40 package checks](https://github.com/diofteso/smoframework/actions/runs/46287213731). Scoped attribution checks cover all eight new helper source/test headers | Closed by replacement for current builds/distribution. The retired sources' historical provenance remains unresolved in the [trace](./helper-provenance.md); no retroactive license grant is claimed |
| LIC-03 / Open | Selected liboqs implementation attribution and exact system OpenSSL redistribution evidence are incomplete; generic OQS license excludes differently licensed submodules | Inventory implementations/configurations, establish applicable terms/attribution and verify notices in each artifact |
| LIC-04 / Verified (bounded) | At `5f7a2cf`, the [RPM build](https://github.com/diofteso/smoframework/actions/runs/46236186124) and [Fedora 39/40 install checks](https://github.com/diofteso/smoframework/actions/runs/46236709754) pass: no upstream test/benchmark development artifacts, and all 18 installed known notice copies match producing-source hashes | Closed for this package-scope/known-copy defect. This is not complete component/legal coverage; unresolved provenance and selected implementation notices remain LIC-02/LIC-03 |
| ARC-01 / Open | `core/runtime/` vs `runtime/`, `core/transport/` vs `transport/`, and `core/storage/` vs `storage/` have unclear documented ownership. Similar names alone do not prove duplicated implementation | Trace target dependencies and call sites; document responsibilities and observed graph; make a decision before moving/deleting modules |
| ARC-02 / Investigating | Core slice gives NodeRuntime one execution graph and a separate listener owner; composition/listener/daemon rollback and full Linux regressions pass at `d5500aa`. Network polling/hooks and old wiring still live in Impl; listener rollback does not promise immediate closure of every store | Characterize remaining initialization, shutdown and protocol boundaries before deleting/moving code. See [RFC 0045](../../RFC/0045-core-composition-and-embedding-boundaries.md) and [CI evidence](./ci-status.md#core-composition-and-portable-package) |
| ARC-03 / Investigating | Minimal 11-file retirement removes incompatible unused Runtime facades and orphan executor/sandbox objects; active worker-pool hashes stay unchanged. Remaining interfaces are deferred explicitly; native engine/installed consumers pass locally, Linux/package CI pending | Verify retained consumers, full Linux runtime and package scope/archive contents; record the pre-alpha API/symbol retirement and consumer rebuild requirement |
| ARC-04 / Open | Three transport contracts differ in representation, callbacks and errors; their consumer/adaptation map is incomplete | Document actual consumers, ownership and adapters; validate translations before consolidating interfaces |
| RFC-01 / Open | The RFC register is not a conformance matrix; a bounded first-pass traceability report now exists, but the full scope remains unreviewed | Classify all RFCs by alpha/deferred scope and trace each in-scope requirement to evidence or a recorded deviation |
| RFC-02 / Open | Historical unified kernel pipeline and actual entry-point composition need an authoritative contract | Record the decision and verify required stages through the real entry points; sensitive details remain in private triage |
| RFC-03 / Investigating | Native actual Kernel/PlanExecutor/EventBus/ActionExecutor composition reproduces duplicate EmitEvent publication and loss of earlier-step Notify actions. The full transport handler is not exercised, and outer handling also owns configured store/audit/echo-response effects | Define per-step consumed/deferred/failed outcomes and one intended effect path, retain all-step actions and preserve host observation/persistence; verify actual adapter behavior. See [wiring investigation](./core-wiring-investigation.md) |
| RFC-04 / Open | Generic DispatchMessage requirement differs from the current request-response implementation and test expectation | Implement target routing or explicitly narrow/enforce supported response-only semantics with a recorded decision |
| API-01 / Investigating | Client surface is declaration-only and its standalone include fails; `smo-debug` is a placeholder. A distinct experimental embedded-engine package and real compile/link/run consumers are being verified; this does not implement the remote client or binary plugin loader | Explicitly defer unsupported surfaces from alpha or provide installed-package compile/link/run consumers and working behavior. Keep supported, experimental and unimplemented surfaces distinct in the [API guide](../api/index.md) |
| AGL-01 / Investigating | At `d4fd81b`, provider indirection coexists with a three-suite implementation restriction, fixed suite-3 composition and concrete codec/session/data-plane/KDF assumptions. The maintainer has amended RFC 0024 to restore extensibility; dynamic unload and live migration remain unverified | Implement the amended profile boundary, lifetime and persisted-key migration without redefining existing IDs/bytes; verify real cross-provider/profile/native interoperability. See [crypto agility](./crypto-agility.md) |
| AFM-01 / Open (design review) | [RFC 0046](../../RFC/0046-engine-integrity-and-automatic-fault-management.md) records confirmed intent for verified-invariant enforcement and independent re-entry; the protected AFM boundary is not implemented. Existing error severity, health and quarantine names do not establish it. Ongoing proposals/clarifications are in the [working design notes](../design/afm-design-notes.md), pending mature RFC amendments | Resolve AFM-Q01–Q10 before affected security-semantic implementation; verify the selected profile against AFM-V01–V12 with actual native/source evidence. Design acceptance and implementation closure remain separate |
| EXE-01 / Investigating | Native probes showed synthetic success duplication and, after its removal, a completed business Error recorded as success. Both observation corrections fail their regression before/pass after with native Debug/Release and installed consumers; latest full CI pending | Verify correlation/summary semantics through the outcome matrix. Successful calls and completed business Error are covered; ordinary Result-error early returns still store no row, and other status/per-node contracts remain separate work |
| EXE-02 / Investigating | The synchronous kernel resolves once for validation and again for execution; resolved plan is not passed onward | Characterize provider invocation/plan identity, then execute the validated snapshot through one resolution owner |
| EXE-03 / Ready for repair | Native real-Scheduler probe accepts an eligible task but reports no queued/running work and returns `result_for_probe-task` without execution; source has no queue insertion | Make admission/queue/result states truthful and separately verify a genuine runner path; no fabricated completion or retry claim |
| OBS-01 / Investigating | Primary contract calls bypass dispatcher metrics; daemon health callbacks return true and membership epoch comes from a clock remainder | Derive observations from actual execution/component/domain state; verify correlated counters, unhealthy checks and genuine epoch values |
| OBS-02 / Investigating | Exporter is started but no production call joins collected spans to its queue; unused global helpers hold separate exporter instances | Actual execution span reaches one owned exporter/local receiving fixture with defined lifecycle and no duplicate drain |
| LIF-01 / Investigating | Event registry discards subscription IDs, publishes cloned service instances and lacks teardown; declaration order would make a naive destructor unsubscribe invalid | Align owner/dependency lifetimes, verify callback teardown/re-registration and remove unused parallel registry wiring unless it has a real consumer |
| INT-01 / Open | `core/transport/secure_session.cpp` retains a full chain-verification TODO; software key rotation spans files and still needs persisted-epoch/crash-recovery coverage | Verify the selected trust policy and negative paths; exercise interrupted writes and restart behavior before claiming the complete enrollment boundary |
| INT-02 / Open | The active daemon injects a sync backend with empty domain deltas/snapshots | Provide a scoped real backend and divergent-two-node/restart convergence evidence, or explicitly defer anti-entropy claims |
| TST-01 / Investigating | Comparator/capture reporting is verified at `9298037`: 33 checks pass on Linux and Windows, full Linux runtime CI passes, and all 112 raw rows/hashes are retained. The fixed-10% gate correctly returns INVALID/UNAVAILABLE (exit 2) and the final summary preserves failure. [Pinned evidence](./ci-status.md#benchmark-analysis-integrity-tst-01) | Workload clocks/counters/simulation semantics and six missing intended selectors remain unresolved; then establish reviewed measured reference data. Do not relax thresholds or promote current output to its own baseline. This does not close TST-01. See [benchmark evidence](../development/benchmarks.md) |
| TST-02 / Verified (reporting) | At `c3f1cf3`, [all required CI checks pass](https://github.com/diofteso/smoframework/actions/runs/46294355853). Seven runtime configurations execute 37 SMO + 66 upstream entries each, with separate reports and no skipped entries; 16 reporting checks pass on Linux and Windows. The three success-only entries/sources are withdrawn | Closed for placeholder withdrawal and honest scope reporting. The initial nested-label rejection, repair and artifact checks are in [CI evidence](./ci-status.md#scoped-test-reporting-tst-02). Compiler behavior remains unverified; labels/counts do not establish feature completeness. See the [test guide](../development/testing.md) |
| TST-03 / Open | PCT-021 tests nonce-derived hashing rather than actual admission/cache behavior; this is missing verification, not proof of a replay defect | Clarify replay vs invitation-consumption requirements and verify real-path repeat/fresh/cross-mesh cases plus promised persistence |
| GOV-01 / Open | Current repository checks verify links, inventories and hashes; they do not prove requirement conformance or complete file-level license coverage | Define reviewed scope/baselines, then add checks for missing evidence and newly introduced drift; document which checks remain manual |

Private security triage is maintained in GitHub drafts under `SECURITY.md`.
Private paths, payloads and draft identifiers are not published in this register.

WASM recovery remains a scoped roadmap question: missing committed headers and
build wiring are known. Recover the original machine's uncommitted work before
choosing integration or explicit deferral; do not recreate absent design by guesswork.

## Licensing convention to evaluate

Use the [REUSE specification](https://reuse.software/spec/) as the candidate
file-level convention: SPDX license expressions, identified copyright holders,
complete license texts and supported annotations for files without comment headers.
`REUSE.toml` or sidecar annotations can cover appropriate non-commentable files.

Before adding headers, distinguish project-owned code from upstream/copied code
and generated material. Preserve upstream grants and notices. A directory name,
Git blame entry or the root Apache-2.0 file alone does not establish the ownership
or licensing of every contained file. Unknown provenance remains unresolved;
bulk-stamping Apache-2.0 would not close LIC-01/LIC-02.

The tag scan above is not a REUSE compliance result. Start with an inventory and
reviewed baseline, then check for new drift while resolving the existing backlog.
Do not advertise full compliance until the actual scope passes its validation.

## Repair and closure workflow

1. Pin the source snapshot and select one behavior or boundary. State what the
   requirement means before judging the code against it.
2. Confirm the discrepancy. Record expected/observed behavior, source/build paths,
   affected scope and a reproduction, or explicitly mark the evidence missing.
3. Decide the disposition: implement the requirement, amend the design with a
   rationale, or defer/remove the advertised capability from this release scope.
4. Make a focused repair with behavior checks proportionate to the change. Keep
   negative/security paths. Avoid tests that merely repeat implementation details.
5. Update the relevant requirement/decision, guide and changelog in the same work
   chunk. Link the gap and exact validation result in the handoff.
6. Mark `Verified` only with source SHA, relevant test/CI evidence and current
   documentation. `Deferred with decision` is not implementation completion.

For architecture diagrams, produce observed component/dependency and deployment
views first. Add sequence views for invitation/enrollment, authenticated session,
operation/audit and restart. Keep future Windows seams visibly proposed until
they exist in the build and native checks.

## Audit exit and next queue

The audit can finish while repairs remain open. Its deliverable is a scoped,
traceable backlog and consistent descriptions, not a claim of perfect software.
Every alpha capability must have an owner, a requirement, an observed code path,
positive and relevant negative checks, and an accurate usage guide. Every other
historical capability must be explicitly unverified, deferred or superseded.

Order repairs by impact: trust boundaries and data loss, redistribution blockers,
the usable two-node path, then architecture/API cleanup and portability seams.
Keep passing Linux baseline checks while repairing these gaps. Revisit release
readiness only after the scoped integration and provenance gates close.
