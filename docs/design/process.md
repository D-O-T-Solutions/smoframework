# Design and RFC process

## Separate discussion, decision and implementation

A discussion explores options. An RFC proposes a specific contract or design.
An accepted decision records the chosen approach. Implementation evidence is
source + tests/CI on an identified commit. None of these implies the others.

Keep the ongoing [AFM design notes](./afm-design-notes.md) as the working record
while invariant, authority and evidence details are being discussed. Separate
maintainer-confirmed points, proposals and unresolved questions there. Promote
mature reviewed decisions into an explicit RFC amendment; a working note does
not silently change RFC status or authorize implementation.

The [Node/mesh execution source trace](./mesh-execution-source-trace.md) takes
precedence over speculative R0 field design while the original job,
certificate, witness and commit semantics are being reconstructed. Record
maintainer clarifications promptly; verify historical/source claims separately.

Use an RFC for protocol, ABI, security semantics, public API, platform boundaries
or substantial source-layout changes. Routine documentation corrections and local
implementation fixes can use a pull request directly.

## Lifecycle

`Draft` → `Review` → `Accepted` or `Rejected`; an accepted RFC can later become
`Superseded`. “Implemented” is recorded separately with source/tests/CI evidence.
Do not use “Frozen” as a substitute for compatibility tests or a support policy.

1. Copy [the RFC template](../templates/rfc.md) to `RFC/NNNN-short-title.md`.
2. Choose an unused number above the highest existing filename in `RFC/` and check
   whether another branch reserves it. The generated register records the current maximum.
3. Record alternatives, migration and acceptance criteria. The maintainer can work
   directly on `main`; external contributors can propose the RFC in a pull request.
4. Record the review decision and update the RFC register. In this single-maintainer
   project the maintainer may accept a decision explicitly; do not invent consensus.
5. Implement separately where useful. Link source, checks and follow-up gaps.
6. Update current guides/specification only for behavior or decisions actually established.

## Existing documents

### Amendments and original design intent

A higher RFC number does not automatically override an earlier invariant.
An amendment must name the affected decisions/sections, why requirements changed,
compatibility/migration impact, retained invariants, the maintainer's decision
and required implementation evidence. Give implementation scope constraints an
explicit exit condition; do not silently turn them into permanent architecture
requirements. Preserve a pinned pre-amendment reference. Assess later fixes
against the original goal and operational evidence before changing them.
New protocol/security/ABI details still require review.

Historical RFCs contain inconsistent status words and two distinct `0032` files.
The [register](./rfcs.md) retains their filenames and reported labels without
retroactively accepting, rejecting or renumbering them. Their implementation status
remains unverified unless separately linked to evidence.

Use the [consistency audit](../project/quality-audit.md) to trace requirements to
build targets, behavior tests, an exact CI commit and current guides. Record
implementation status separately from this design lifecycle. A discrepancy can
be resolved by a code repair, a reasoned design amendment, or explicit deferral;
do not rewrite historical acceptance labels to conceal it.

The old `SPEC.md` is retained under `docs/archive/specification/` as a design baseline pending a dedicated
conformance audit. It does not erase an implementation gap or certify compliance.
Current user/developer guides describe observed behavior. Resolve disagreements
explicitly in a reviewed change and update both sides.
