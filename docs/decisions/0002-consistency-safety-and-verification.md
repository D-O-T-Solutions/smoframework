# ADR 0002: Prioritize control, consistency, safety and verification

- Status: Accepted from the maintainer's direction
- Date: 2026-11-29
- Scope: Engineering priorities, audit, architecture evidence and change workflow

## Context

The maintainer identifies fragmented implementation, unclear responsibilities,
possible duplication, large orchestration objects, excessive abstraction and
inconsistent licensing/documentation as essential work before further feature
growth. Historical discussions include repeated refactors, but their conclusions
are not consistently connected to current requirements, code and executable checks.

Recovered Linux CI establishes a build/test baseline. It does not establish that
the intended feature set, layered architecture or trust boundaries are complete.
The planned `v0.1.0-alpha.1` milestone remains subject to demonstrated behavior
and release gates; there is no deadline-based completeness claim.

## Decision

Prioritize the ability to understand, control, verify and safely change the
system. Start with a read-only consistency audit and explicit gaps before
choosing implementation changes. Use the
[audit plan and gap register](../project/quality-audit.md) as the detailed record.

For every alpha capability, connect the requirement/RFC section, any design
decision, actual source and build target, relevant positive/negative behavior
checks, exact CI commit and current usage guide. Missing evidence remains marked
unverified; discussion labels and test counts do not close a requirement.

Evaluate architecture by responsibilities, dependency direction, data ownership,
lifecycle, concurrency and resource/error handling. Similar directory names or a
large file alone do not justify merging or splitting modules. A composition root
may orchestrate services; a proposed abstraction must explain the boundary it
owns, current consumers and the behavior it makes independently verifiable.

Record licensing/provenance per file or supported annotation scope after
ownership and upstream grants are established. Preserve copied code's notices
and unresolved origins. Review the proposed REUSE convention before migrating
headers in batches; do not assume a root license resolves every file.

Parallel reviewers have distinct read-only audit scopes. One coordinator
cross-checks findings, resolves overlaps and publishes the combined backlog.
Implementation tasks then have bounded ownership and closure criteria; one
coordinator integrates focused changes on `main` while preserving the Linux checks.

Record suspected security vulnerabilities through the existing
[private GitHub reporting policy](../../SECURITY.md). Public audit documents can
record general verification work; private vulnerability details are not a public
gap-register or discussion artifact.

## Consequences

The next deliverable is an observed architecture/requirement map and a prioritized,
evidence-backed repair queue. The audit may finish with unresolved gaps; it does
not certify perfection. Prioritize trust boundaries/data loss, redistribution
blockers and the usable two-node path before broader API and Windows work.

Existing active source paths stay stable while their responsibilities are audited.
Refactors must identify the specific gap they close and the behavior checks that
prove preservation. When implementation and RFC disagree, repair the code, amend
the design with rationale, or explicitly defer the capability from release scope.

Current guides, status, roadmap and release notes must describe the same scoped
behavior. History remains intact. This decision changes work priorities; it does
not retroactively accept historical RFCs or declare their implementations complete.
