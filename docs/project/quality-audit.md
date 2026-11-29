# Consistency audit and gap register

Active audit plan, **2026-11-29**. Initial source snapshot: `1330918`.
This follows baseline recovery; it does not certify feature completeness.
The next release target remains `v0.1.0-alpha.1`, subject to the
[roadmap](./roadmap.md) and [release policy](./versioning.md).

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

## Proposed parallel audit assignments

A useful review team is one coordinator plus three independent reviewers.
These are assignments for a requested parallel review, not a claim that agents
have already completed them.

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

These entries seed the audit from existing evidence. They are not an exhaustive
assessment of the repository. Status values are `Open`, `Investigating`,
`Ready for repair`, `Verified`, or `Deferred with decision`.

| ID / status | Evidence and gap | Closure condition |
| --- | --- | --- |
| LIC-01 / Open | A text scan at the snapshot found 481 tracked C/C++ files outside `third_party/` and `docs/`; 12 contain `SPDX-License-Identifier`, none contain `SPDX-FileCopyrightText`. This measures tags only, not ownership or complete licensing information | Classify provenance first; establish valid holders/license expressions; annotate in reviewed batches and validate the chosen file-level convention |
| LIC-02 / Open | [Dependency review](./third-party.md) records unresolved clipboard/readline-compatible helper provenance, selected liboqs algorithm notices and exact OpenSSL redistribution evidence | Resolve or replace each scoped dependency with recorded evidence; verify the actual release artifacts |
| ARC-01 / Open | `core/runtime/` vs `runtime/`, `core/transport/` vs `transport/`, and `core/storage/` vs `storage/` have unclear documented ownership. Similar names alone do not prove duplicated implementation | Trace target dependencies and call sites; document responsibilities and observed graph; make a decision before moving/deleting modules |
| RFC-01 / Open | All 45 entries in `docs/design/rfc-register.json` explicitly lack an implementation audit; historical Accepted/Frozen labels are not conformance evidence | Inventory all RFCs by release scope; trace each in-scope requirement to implementation/tests, or record a specific deviation/deferral |
| API-01 / Open | `sdk/client/client.h` has declaration-only client surface; `cmd/smo-debug/main.cpp` remains a placeholder | Choose supported/internal/deferred surfaces; compile and execute examples for supported APIs and correct advertised scope |
| INT-01 / Open | `core/transport/secure_session.cpp` retains a full chain-verification TODO; software key rotation spans files and still needs persisted-epoch/crash-recovery coverage | Verify the selected trust policy and negative paths; exercise interrupted writes and restart behavior before claiming the complete enrollment boundary |
| TST-01 / Open | Legacy benchmark comparison uses unmeasured constants, unmatched names and wrong direction for `elapsed_seconds`; some workloads are simulations | Correct workload identity, clocks/units, required metric coverage and comparator direction; record measured reference data and its environment before trusting a regression gate |
| GOV-01 / Open | Current repository checks verify links, inventories and hashes; they do not prove requirement conformance or complete file-level license coverage | Define reviewed scope/baselines, then add checks for missing evidence and newly introduced drift; document which checks remain manual |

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
