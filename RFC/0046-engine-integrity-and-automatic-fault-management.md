# RFC 0046 — Engine integrity and Automatic Fault Management

- Status: Review
- Authors: Nguyễn Đức Cảnh (`dotlinux26`), DiOfTeSo maintainers
- Created: 2026-12-04
- Updated: 2026-12-04
- Extends: RFC 0002, 0004, 0006, 0007, 0008, 0016, 0021, 0045
- Related: RFC 0017, 0018, 0024, 0035, 0037, 0039, 0040
- Supersedes: None; explicit proposed clarifications are listed below
- Implementation: Not implemented as the boundary specified here
- Decision scope: Maintainer-confirmed architectural intent; mechanisms and protocol remain under review

## 1. Purpose and reading guide

SMO must preserve its identity, authority and capability model through actual
execution, rather than merely assemble modules that individually expose those
concepts. A valid credential, successful function return or healthy-looking
process does not establish that an operation preserved the system's security
invariants.

This RFC consolidates the maintainer's supplied AFM design discussion and the
current core investigation. It records what the maintainer has already chosen,
what engineering consequences follow, and what remains undecided. It is a design
record for review before implementation; it does not authorize agents to invent
security semantics while repairing the codebase.

**Central intent:** ordinary operational faults use ordinary fault handling.
Engine Automatic Fault Management (AFM) activates only on a verified violation
of a defined protected security invariant. Activation invalidates the node's
current operational trust. That node cannot clear the event or restore that
trust itself; re-entry belongs to an independent Identity/Authority procedure.

The word **must** states a requirement of this proposed design, not evidence
that current SMO already satisfies it. Section 2 distinguishes confirmed intent
from proposed mechanisms. Section 15 lists decisions required before coding.
Implementation acceptance remains separate from design acceptance.

## 2. Decision register and provenance

The source is the maintainer-supplied design conversation, consolidated on
2026-12-04. Earlier suggestions in that conversation are not all accepted
requirements. Later explicit clarifications establish the following intent.

| ID | Maintainer-confirmed intent | Consequence |
| --- | --- | --- |
| AFM-D01 | Cleanup and coherent core wiring precede feature growth | Do not bolt a new security manager onto contradictory execution paths |
| AFM-D02 | AFM protects engine security invariants, including authority/capability intent | Scope includes verified semantic abuse through otherwise valid operations, beyond binary tampering alone |
| AFM-D03 | Ordinary faults and engine AFM are different classes | Timeout, resource failure, rejection or crash alone cannot establish an AFM violation |
| AFM-D04 | AFM acts automatically without a normal runtime override | Applications, operators and plugins cannot reset an activated state through ordinary control APIs |
| AFM-D05 | A node marks itself, or acts only within explicitly granted scope | No implicit mesh-wide quarantine, emergency privilege or self-issued capability |
| AFM-D06 | Activation ends the current operational trust state | Restart, reconnect, plugin replacement and a new health result cannot restore that state |
| AFM-D07 | Identity and Authority own independent re-entry | Recovery is a new approved admission decision, not a local undo operation |
| AFM-D08 | Protected enforcement remains present while detection can evolve | Plug-in/plug-out must not become a way to remove required enforcement |
| AFM-D09 | Versioned rules must identify violations accurately | Each rule needs explicit evidence requirements and legitimate-use counterexamples |
| AFM-D10 | Official API/SDK/app/plugin use must not require engine compromise | Preserve intended extensibility through explicit capability boundaries |
| AFM-D11 | Implementation follows a reviewed design | Agents may expose a contradiction or propose an amendment; they cannot silently redefine trust semantics |

The component split, state names, evidence fields, update workflow and test
matrix below are **proposed engineering mechanisms**. The discussion authorizes
recording them for review, not claiming their acceptance or implementation.
No wire opcode, capability identifier, storage schema or public ABI is allocated
by this RFC.

## 3. Problem and present baseline

The [core wiring investigation](../docs/project/core-wiring-investigation.md)
describes source/probe evidence at identified commits: overlapping ownership,
multiple action consumers, synthetic observations, incomplete scheduler behavior
and telemetry that does not always represent actual domain state. Some bounded
repairs have landed; the [gap register](../docs/project/quality-audit.md) remains
the authority for their individual closure conditions.

These findings do not establish that an AFM subsystem already exists. In
particular:

- An `Error` with `Critical`/`Alert` severity is not a verified AFM decision.
- A node lifecycle flag, HTTP health response or telemetry event is not durable
  trust invalidation or a mesh-wide revocation decision.
- A native contract or abstract plugin interface is not a protected loader,
  isolated detector or non-bypassable enforcement path.
- Local TCP portability and an installed engine consumer do not establish an
  authenticated native Linux ↔ Windows product, much less AFM interoperability.

The implementation baseline for this RFC is committed source `1f11f7e`.
Uncommitted repair probes/tests are not promoted into implementation evidence.
Native Linux testing was deferred at the maintainer's request on 2026-12-04
because that machine is off. This RFC change performs documentation validation;
it does not claim a new Linux runtime test.

AFM must not conceal existing defects by relabeling every unexpected result as
tampering. Ordinary correctness, ownership, authorization and persistence still
need their own repairs and evidence.

## 4. Scope, terminology and non-goals

| Term | Meaning in this RFC |
| --- | --- |
| Operational fault | Business failure, timeout, unavailable dependency, capacity exhaustion or other ordinary failure handled through existing error/lifecycle contracts |
| Protected invariant | A precise property of engine integrity or identity/authority/capability semantics, with a defined owner and permitted transitions |
| Observation | Input to evaluation; it may be incomplete, stale, malformed or untrusted |
| Verified violation | A rule-specific conclusion supported by the required evidence and provenance checks, identifying the protected invariant actually broken |
| AFM activation | The protected transition invalidating current operational trust and initiating local containment |
| Operational trust instance | The currently admitted participation context; a conceptual boundary, not a new field or an alias for the existing governance epoch |
| Containment | Restriction of this node's protected operational paths; no destructive action against devices or unrelated peers |
| Re-entry | Independent reassessment and admission controlled by Identity/Authority, with the previous invalidation retained |

Two functional layers are sufficient to describe the intent: ordinary fault
handling and engine security-invariant enforcement. Detectors, an enforcement
core and an optional independent supervisor are responsibilities, not proof of
three independent trust domains. There is no recursive chain of all-powerful
"fault managers watching fault managers."

Non-goals are a general EDR/antivirus system, universal tamper detection, a new
consensus protocol, a mechanism for punishing users, automatic destruction of
data/keys, remote peer shutdown, or a live binary-plugin ABI. AFM does not turn
every historical RFC claim into an implemented product feature.

The AD CS analogy in the design discussion motivates a distinction between
credential validity and preservation of security intent. No comparative product
claim or assertion that all such abuse modifies engine code is needed here.

## 5. Threat model and enforceable limits

AFM targets defined invariant violations caused by untrusted inputs, misuse of
permitted interfaces, unauthorized state transitions and interference with
protected execution or enforcement. A violated invariant can require containment
regardless of the actor's claimed intention. The technical conclusion does not
by itself prove a person's intent or identify a culprit.

The enforcement model must state which components remain trusted for each rule:
engine code, host process, detector, persistence, OS boundary, release authority
and mesh authorities. Evidence from a compromised component cannot automatically
prove that same component's integrity.

"No runtime override" means that the supported runtime control model has no
transition that clears a confirmed activation. It is not a claim that an
ordinary user-space library can prevent all memory writes by a sufficiently
privileged OS actor, malicious host or compromised kernel. Windows exposes
process access rights, including memory modification; Linux mediates process and
object operations through kernel credentials/access control. These platform
models are dependencies of protection, not protection created by a C++ class.
See [Microsoft process security](https://learn.microsoft.com/en-us/windows/win32/procthread/process-security-and-access-rights)
and [Linux kernel credentials](https://docs.kernel.org/security/credentials.html).

A detector in the same native address space is part of that process's trusted
code base. A narrow interface does not isolate it from engine memory. If the
design requires protection from an untrusted native plugin or host, it must
select an actual isolation/trust mechanism and test it. No claim of independent
protection follows merely from different classes, threads or shared libraries.

Debugging, reverse engineering, accessibility tools and instrumentation are not
violations solely because those techniques are present. Rules must identify the
protected invariant and distinguish a supported development/maintenance profile
from the operational profile. A development profile must not silently claim the
same mesh admission/protection guarantees.

## 6. Layering and ownership proposal

```text
Application / SDK / CLI / web or desktop adapter
                    |
           canonical execution boundary
                    |
       domain validation + capability decisions
                    |
            runtime / effect owners

Domain/runtime observations --> rule evaluation --> evidence validation
                                                     |
                                           protected AFM transition
                                                     |
                                      canonical node lifecycle + gate
                                                     |
                                    bounded containment / persistence

Identity + Authority --> independently reviewed re-entry procedure
Telemetry             <-- read-only decision/outcome observations
```

| Responsibility | Owns | Must not own |
| --- | --- | --- |
| Ordinary fault handling | Operation failure, retry and ordinary degraded/recovery behavior | Inferred permanent trust invalidation from severity alone |
| Detectors / rules | Observation evaluation and bounded evidence submission | Authority to reset trust, mint grants or command arbitrary peers |
| AFM enforcement core | Validation of activation conditions, monotonic decision and protected local admission restriction | Compiler, general scheduler, transport, identity issuer, exporter or plugin service locator |
| Node lifecycle owner | Authoritative lifecycle transition and operational eligibility projection | A separately writable parallel "safe node" flag |
| Effect adapters | Specific stop/deny/persist/report effects and their outcomes | New discretionary powers inferred from an incident |
| Identity / Authority | Independent re-entry and mesh decisions under existing governance | Runtime override that erases an earlier AFM activation |
| Observation | Correlated audit, metrics and decision/status read models | Trust restoration, admission or command authority |

The enforcement core must remain small. Composition explicitly supplies required
ports and lifetimes. Detectors receive only the inputs they need; ordinary
plugins do not receive mutable handles to enforcement or lifecycle internals.
Do not introduce another global registry containing cloned live services.

The required AFM profile is established before operational participation. A
node cannot join normally, discover that required protection is absent, and
continue claiming that profile. Missing or failed protection blocks eligibility;
it is not automatically proof of an integrity violation.

## 7. Protected invariant catalog

The following are candidate invariant families. Each needs a concrete rule and
source-to-effect trace before being enabled. Their names allocate no runtime IDs.

| Family | Required property | Important distinction |
| --- | --- | --- |
| Grant provenance | Effective capabilities originate from the authorized issuance/delegation path and valid scope | Caller declarations and available services are not grants |
| Authority scope | A permitted operation cannot expand its issuer's authority beyond the governing rules | A valid signature alone does not establish permission for every action |
| Execution integrity | Required decisions remain attached to the operation and effects they authorize | A service callback must not become an alternative privileged entry point |
| Protected transition integrity | Only defined state transitions can change enforcement/eligibility | An ordinary error code or healthy metric cannot reset trust |
| Extension integrity | Required enforcement cannot be removed by an ordinary plugin operation | Supported extension is allowed; disabling its security prerequisite is not |
| Recovery integrity | An invalidated trust instance cannot resume through local state reset or replay of old admission evidence | Fresh process state is not fresh independent approval |

A rejected request that the existing boundary correctly prevents is generally
evidence of successful enforcement, not evidence that this node violated an
invariant. Remote malformed inputs must not become a cheap way to invalidate a
healthy receiving node. A rule must distinguish an attempted violation from an
actually established protected-state violation.

The catalog must state whose invariant was broken and whose trust is affected.
Local AFM activation cannot be justified solely by an accusation about a remote
peer. Scope-changing actions require the corresponding independent authority.

## 8. Fault classification and rule contract

| Observed condition | Required disposition |
| --- | --- |
| Ordinary operation error / timeout / capacity limit | Existing error, retry and lifecycle behavior; no AFM activation merely from failure |
| Invalid external request correctly rejected | Reject and record according to policy; do not burn the receiver's trust |
| Incomplete evidence, ambiguous anomaly or detector suspicion | Record an unverified observation; no irreversible AFM finding |
| Required detector or evidence service unavailable | Block/limit affected protected participation under a defined availability policy; no invented violation |
| Verified protected-invariant violation | Activate AFM locally; current operational trust becomes unusable |
| Remote incident report | Authenticate, scope and evaluate according to mesh policy; no automatic global authority |

Each enabled rule must define at least:

1. Stable rule identity, version, owner, provenance and compatible engine/profile.
2. The exact invariant, legitimate state transitions and protected subject.
3. Accepted evidence sources, their trust assumptions, bounds and freshness.
4. A deterministic verification predicate over the required observations/state.
5. The distinction between rejection, suspicion, unavailable verification and a
   confirmed violation; neither scores nor severity labels substitute for it.
6. Permitted local effects and any separately authorized reporting/action scope.
7. Legitimate-use counterexamples, boundary cases, expected false positives and
   false negatives, and the limits of the detection claim.
8. Versioned fixtures, resource budget, error behavior and release acceptance.

Identical accepted evidence and relevant state under the same rule/profile must
produce the same classification. Time-dependent decisions use supplied clocks
and explicit freshness rules, not hidden wall-clock reads.

Detection submits evidence; the protected core validates provenance, completeness
and rule applicability before committing a decision. A plugin's signature proves
its attributed origin under the chosen trust model, not the truth of its claim.
Untrusted plugins cannot directly invoke "invalidate trust" with arbitrary data.
The design must choose either sufficiently independently verifiable evidence or
an explicitly trusted detector boundary for each rule.

## 9. State, containment and persistence proposal

### 9.1 Keep operational failure and trust invalidation distinct

The following names describe proposed decision semantics, not new NodeState enum
values or a separate writable node-status database.

```text
Not eligible --> Operationally eligible
                        |
                        | verified violation, committed AFM decision
                        v
            Current trust invalidated (latched)
                        |
                        | independent reassessment and new admission
                        v
             New operational trust instance

No transition restores the invalidated instance.
```

The canonical node lifecycle owner integrates this eligibility condition. An
ordinary `QUARANTINED`/`DEGRADED` state and AFM invalidation cannot be treated as
interchangeable if the former has a normal recovery transition. A lifecycle
transition to `ACTIVE` must not override an existing AFM restriction.

Repeated reports/activation requests must be idempotent with respect to the
restriction while preserving appropriate evidence lineage. Duplicate delivery
does not justify duplicate business effects or another independent trust reset.

### 9.2 Containment scope

Once a violation is confirmed, the local protected gate must stop accepting new
ordinary protected work without waiting for mesh connectivity, export, operator
approval or a successful audit write. The node cannot create emergency authority
or broaden capabilities to contain itself.

Required behavior includes refusal of normal privileged submissions and
authority/grant-producing work under the invalidated trust instance. Every real
entry point and deferred-work owner must consult the canonical eligibility
decision; protecting only the CLI or network adapter is insufficient.

An implementation must separately define the fate of already admitted work,
queued retries, external side effects and open sessions. It cannot promise to
undo an effect already committed elsewhere. Bounded safe termination, refusal
of new effects and outcome recording need explicit owners. AFM activation is
neither transactional rollback nor a generic cancellation guarantee.

Only narrowly specified diagnostic/recovery communication may remain. It must
not carry ordinary execution or mint new privileges. Its authentication, scope,
rate/resource bounds and behavior under untrusted local state require review.
No kill-device, erase-disk or delete-all-keys behavior is proposed.

### 9.3 Durable invalidation

The decision must survive ordinary restart, update and plugin replacement.
Evidence and state need crash consistency, integrity, replay/rollback semantics
and a named storage owner. A local editable file, monotonic-looking counter or
hash chain does not alone establish rollback resistance against its controller.

Failure to persist must not reopen the in-memory gate. Equally, a failed write
means restart safety has not been proved. Before implementation acceptance the
design must choose a restart/admission rule for missing, stale, corrupt or
unavailable invalidation evidence, and the independent trust anchor or witness
needed for its claimed threat model. Do not treat an absent record as proof
that this is a newly trusted node.

Separate the immediate restriction from bounded persistence/reporting attempts.
Disk exhaustion or an unavailable audit sink cannot stall containment forever.
Audit failures must remain observable without recursively generating unbounded
AFM events or activating AFM merely because logging failed.

## 10. Mesh scope and independent re-entry

Local containment, authenticated incident reporting, peer-local treatment and
mesh-wide governance decisions are four different actions. AFM gives a node no
default right to revoke another node, change an epoch, sign on behalf of an
authority or replace governance thresholds.

An incident notice must distinguish self-reported restriction from independent
verification and a committed mesh decision. Any future encoding needs subject,
scope, provenance, freshness/replay handling and privacy rules; no new packet
type is selected here. The reporting path uses existing crypto abstractions and
the compatibility/agility constraints of [RFC 0024](./0024-crypto-suite-freeze.md).

Partitioned peers cannot be promised simultaneous awareness of a local event.
Local blocking is immediate within the stated implementation boundary; remote
restriction depends on authenticated delivery and the specified admission,
session and governance rules. A signed notice alone neither proves an
uncompromised reporter nor creates global revocation authority.

Re-entry must establish all of the following through an independent procedure:

- The prior trust invalidation remains recorded and cannot be reset by the node.
- Identity/Authority validate the reassessed node and the required engine/profile
  against a stated source of evidence.
- Old admission material, sessions and cached grants cannot silently stand in
  for the new approval; exact credential/epoch/cache handling must be specified.
- The new admission is bound to its intended identity, mesh and approved context,
  with a traceable relationship to the prior incident where policy requires it.
- Authority unavailability leaves re-entry unavailable; it does not grant a
  temporary local override or permit forced execution through governance.

Whether re-entry retains NodeID, rotates keys, uses an existing governance action
or requires a new versioned message is unresolved. Creating a fresh local key
or reinstalling the binary is not independent approval. The physical device
need not be banned forever; the invalidated operational trust instance cannot
be resurrected.

## 11. Extension, maintenance and rule evolution

Required enforcement is a protected engine component. Detection modules may
evolve behind a reviewed interface, but ordinary plugin enable/disable cannot
remove the required enforcement profile during operational participation.
The earlier discussion's plug-in/plug-out direction is preserved with this
boundary; it does not promise arbitrary hot unload.

Proposed maintenance sequence:

1. Stop ordinary operational participation under the old profile using the
   defined lifecycle procedure; retain any invalidation evidence.
2. Validate replacement engine/rules/detectors for origin, integrity, dependency
   compatibility and the approved protection profile.
3. Replace only with safe quiescence and explicit ownership of callbacks,
   threads, queued work and code/data lifetime. Failure remains non-operational.
4. Re-establish operational eligibility through the applicable admission policy.
   An invalidated trust instance still requires independent re-entry.

Rule distribution/update authority and mesh membership authority are distinct
roles even if a deployment assigns both to the same organization. Their grants,
keys and verification policies must be specified. No download endpoint becomes
an automatic source of trusted executable rules.

Rule versions need reproducible evidence, provenance/signature policy,
compatibility, rollout and withdrawal criteria. An upgrade must not clear an
activation; rollback must not erase the incident or re-enable a previously
invalidated trust instance. The minimum acceptable rule/profile after rollback
is an admission-policy decision, not a plugin-local choice.

"Immutable core" means no permitted ordinary runtime weakening within a chosen
version/profile. Authenticated reviewed software maintenance remains possible.
It does not imply immutable silicon or make an update authority infallible.
More rules or more layers do not establish greater security without evidence.

## 12. API, telemetry and data boundaries

No stable C++ API, plugin ABI or wire schema is frozen here. The required port
responsibilities are:

| Port | Contract to specify before implementation |
| --- | --- |
| Observation submission | Bounded typed observations, authenticated/attributed producer where required, validation and explicit rejection |
| Rule evaluation | Versioned deterministic decision, evidence requirements, uncertainty/unavailability and resource limits |
| Protected decision | Idempotent restriction and evidence lineage; no reset method exposed to ordinary callers |
| Eligibility query | Consistent read model used by actual operation/effect owners, with lifetime and concurrency semantics |
| Persistence | Crash-consistent decision/evidence storage with restart and rollback policy |
| Containment adapter | Narrow permitted effects, observable outcomes and bounded shutdown behavior |
| Recovery admission | Independent Identity/Authority evidence and transition; separate from local observation APIs |
| Observation output | Decision ID, rule/profile version, subject/scope, evidence reference, outcome and correlation |

Telemetry reports what was observed, decided and completed. A healthy exporter,
successful HTTP response or empty queue cannot declare the node trusted.
Observed violations, unverified observations, activated decisions and failed
effects must remain distinct counters/events. No fabricated success, synthetic
completion or "always true" health callback may stand in for this evidence.

Keep sensitive evidence out of broadly readable logs/metrics. Redaction,
retention, authorization and bounded evidence size require a data contract.
Private security reports follow [SECURITY.md](../SECURITY.md); public RFCs do not
publish private triage payloads or identifiers. Local audit persistence and
remote telemetry export are separate outcomes; neither may block the immediate
restriction indefinitely.

## 13. Relation to existing RFCs and proposed clarifications

This RFC preserves earlier design intent; its higher number grants no automatic
precedence. The following effects require explicit review, not silent edits to
historical labels or existing wire semantics.

| Existing design | Retained invariant | Proposed clarification / implementation impact |
| --- | --- | --- |
| [0002 Capability](./0002-capability.md), [0004 Trust](./0004-trust.md) | Explicit authority and bounded capability | AFM cannot invent grants; protected invariants include legitimate-operation abuse that actually violates scope |
| [0006 Identity](./0006-mesh-identity-certificate.md), [0007 Enrollment](./0007-enrollment-protocol.md) | Identity and authority-controlled admission | Define independent re-entry and handling of old credentials/sessions; current exact protocol remains open |
| [0008 Error Model](./0008-error-model.md), Decisions §4 | Structured errors and ordinary severity-driven response | Severity-driven quarantine/alert is not AFM activation; a verified invariant decision is additionally required |
| [0016 Governance](./0016-governance-protocol.md), Decisions §1/§2 and AMEND-7 | Governance does not force execution; local plugin scope; liveness is not revocation | L0 plugin control cannot detach required enforcement; outage or missing heartbeat cannot alone invalidate AFM trust |
| [0021 FSM Rules](./0021-fsm-rules.md), Decisions §2–§4 | Explicit transitions and one authoritative lifecycle | No parallel writable safe-status flag; no timeout or ordinary recovery transition clears an AFM restriction |
| [0024 Crypto Agility](./0024-crypto-suite-freeze.md) | Stable existing profile meanings and replaceable implementations through reviewed boundaries | AFM evidence/update/re-entry must not hardcode one crypto backend or invent new suite IDs |
| [0045 Composition](./0045-core-composition-and-embedding-boundaries.md) | Canonical execution, narrow ownership, observation separate from authority | Integrate AFM at real entry/effect boundaries; do not create another runtime/service-locator God object |

For RFC 0021's timeout requirement, waiting/evaluation/effect steps must terminate
or take a defined safe fallback. An invalidated trust instance is not a waiting
operation that becomes trusted after a timeout. Scheduling an investigation or
timing out recovery does not reopen participation.

No existing enum layout, ErrorCode encoding, stored event hash, packet format,
suite definition, key or capability identifier changes as part of this document.
Any subsequent amendment must state its compatibility and migration explicitly.

### Compatibility and migration requirements

Existing binaries must not acquire a new irreversible trust-loss behavior merely
because an old error code is reinterpreted. A future implementation must inventory
current error/quarantine/recovery callers and give any changed behavior an
explicit migration decision. Existing stores require versioned, recoverable
migration and unchanged interpretation of historical evidence unless a reviewed
format transition says otherwise.

A mesh that requires an AFM profile needs a specified admission/version policy
for older nodes and mixed Linux/Windows protection capabilities. A peer that
cannot supply the required profile is unsupported for that profile; it must not
silently advertise equivalent protection or be accused of a verified violation
solely for being an older version. The rollout policy cannot retroactively make
old binaries obey enforcement they do not contain.

Future public APIs, plugin ownership/lifetime, dependency licenses and installed
artifact notices need review in their implementation changes. This RFC adds no
dependency, stable ABI or loader support claim. A compatibility adapter is
permitted only with a named consumer and explicit limits; it cannot bypass the
protected boundary to preserve an old convenience API.

## 14. Alternatives and tradeoffs

| Alternative | Assessment |
| --- | --- |
| Escalate every fatal error into AFM | Rejected direction: conflates ordinary availability/correctness problems with verified security violations and creates avoidable denial of service |
| Make enforcement an ordinary removable plugin | Rejected direction: allows the extension mechanism to remove its own required protection |
| Let operators/authorities clear the local AFM flag | Rejected direction: bypasses independent re-entry and restores the invalidated trust instance |
| Let one node automatically revoke any reported peer | Rejected direction: exceeds capability/governance scope and makes reports a control channel |
| Put detection, issuance, storage, scheduling and recovery in one global manager | Rejected direction: reproduces current ownership and common-mode failure problems |
| Add arbitrary hot-loaded detectors immediately | Deferred: loader ABI, isolation, code lifetime and provenance are not established |
| Start with a small required profile and explicit ports | Proposed: easier to trace/test, but still requires a chosen root of trust and actual end-to-end enforcement |

Stricter local containment trades availability for preservation of a confirmed
boundary. False activation is therefore a serious correctness/security defect,
not an acceptable substitute for detection accuracy. Availability-only safeguards
may stop work without manufacturing an irreversible integrity finding.

## 15. Decisions required before implementation

| ID | Unresolved decision | Required result / owner |
| --- | --- | --- |
| AFM-Q01 | Exact first protected invariants and rules | Maintainer-approved predicates, subjects, evidence and legitimate counterexamples; no catch-all "something went wrong" rule |
| AFM-Q02 | Trust anchor and isolation profile on Linux/Windows | Stated TCB, supported attacker privileges, trusted vs isolated detector/host model and demonstrable limits |
| AFM-Q03 | Relationship to canonical Node FSM | One lifecycle owner, invalidation/eligibility representation and transition mapping; no second mutable node-status authority |
| AFM-Q04 | Durable invalidation and rollback resistance | Storage/restart protocol, failure behavior and independent evidence assumptions under power loss, deletion and rollback |
| AFM-Q05 | In-flight work, retries and sessions | Effect-by-effect containment boundary, safe completion/cancellation limits and exact result semantics |
| AFM-Q06 | Reports and peer treatment | Authenticated scope, replay/freshness/partition behavior and governance integration; no implicit global revoke |
| AFM-Q07 | Independent re-entry | Identity/keys/credentials/cache handling, approvers/evidence and a new admission context that cannot revive old trust |
| AFM-Q08 | Rule/plugin release and maintenance | Trusted publisher policy, profile negotiation, isolation/ABI if needed, safe replacement and rollback behavior |
| AFM-Q09 | Profile unavailable vs verified violation | Safe non-operational behavior without false violation; bounded recovery and diagnostics |
| AFM-Q10 | Acceptance and release scope | Decide whether any AFM profile gates a particular release; current native two-node MVP is not silently redefined |

These are review questions with concrete deliverables, not permission requests
for routine cleanup. Implementers must stop an affected security-semantic change
at an unresolved decision and return a proposal/evidence instead of filling the
gap with a default chosen for convenience.

## 16. Validation and acceptance criteria

Implementation requires a requirement → actual source/target → real entry point
→ behavior check → pinned CI/native evidence chain for each enabled invariant.
Compilation, file counts and synthetic stand-ins do not close these gates.

| Gate | Required observable evidence |
| --- | --- |
| AFM-V01 Classification | Ordinary failures, malformed/rejected requests, suspicions and unavailable detectors do not masquerade as verified violations |
| AFM-V02 Valid use | Supported API/SDK/app/extension operations within capability complete without false activation; include negative and boundary cases |
| AFM-V03 Rule precision | Each enabled predicate has supported evidence, legitimate counterexamples, malformed/stale/incorrect-subject cases and reproducible outcomes |
| AFM-V04 Local enforcement | A confirmed decision blocks new protected work through every actual entry/deferred-effect owner; no success-only facade |
| AFM-V05 Non-restoration | Restart, reconnect, ordinary lifecycle recovery, local reset and plugin/rule replacement cannot restore the invalidated instance |
| AFM-V06 Storage/effect failure | Crash points, disk/audit/report failure and partial containment preserve the declared restriction/restart semantics without deadlock |
| AFM-V07 Scope | Self-reports/remote accusations cannot acquire peer or mesh authority; disconnected operation obeys the documented limits |
| AFM-V08 Re-entry | Independent approved admission works; old credentials/session/cache/replayed approval do not replace it; lack of authority leaves it unavailable |
| AFM-V09 Extension/maintenance | Required enforcement remains present; missing/incompatible/failed replacements cannot silently run under the required profile |
| AFM-V10 Observation | Actual decision/effect outcomes correlate with audit/metrics; no fake healthy state or fabricated completion; sensitive evidence remains restricted |
| AFM-V11 Native portability | Same specified profile tested on native Linux and Windows with real sources/adapters; unsupported platform protection is reported as unavailable |
| AFM-V12 Product integration | Authenticated cross-machine Linux ↔ Windows operation and scoped AFM/re-entry scenarios, when their contracts are approved; loopback/package examples are insufficient |

Tests must use isolated fixtures and approved bounded scenarios. Private
security investigations retain private reporting boundaries. No existing
benchmark threshold, negative check or baseline-review requirement is relaxed
to make AFM appear ready. Passing one test profile does not certify all possible
tampering, common-mode compromise or abuse.

## 17. Delivery sequence and current work limits

1. Review this RFC and close the security-semantic decisions for the first profile.
2. Continue the existing core audit/repairs: canonical ownership, truthful
   outcomes/action effects, composed APIs, storage integrity and native platform
   seams. Retain the original RFC intent when resolving later contradictions.
3. Specify the chosen rule/eligibility/persistence/re-entry contracts and their
   migration impact before allocating ABI/wire/schema identifiers.
4. Implement bounded slices with real consumers and failure-path verification;
   obtain independent review of the enforcement and trust assumptions.
5. Demonstrate the approved profile across native Linux/Windows, then update
   support/release claims from exact evidence.

This RFC creates no AFM production code, rule-download mechanism or automatic
quarantine policy. The existing gap register remains the single repair tracker;
do not duplicate every core finding into a second competing backlog. The
maintainer's no-WSL requirement and `D:/LIB` dependency/build location remain in
force. Linux runtime testing resumes when the machine is available and the
corresponding work is resumed; no Linux availability is required to review this
design document.

## 18. Decision record and implementation evidence

On 2026-12-04 the maintainer requested one thorough RFC consolidating the design
discussion before more implementation/testing. AFM-D01–D11 summarize explicit
intent in that discussion. They do not mean every mechanism in this RFC has
been approved. Overall status is **Review**; Q01–Q10 and the proposed
clarifications to existing RFCs require recorded decisions.

No consensus, new security guarantee, implemented AFM profile or successful AFM
cross-platform test is claimed. Future updates must name the decision, affected
sections, source SHA, enabled profile and relevant verification evidence.
Current background evidence remains in the [wiring investigation](../docs/project/core-wiring-investigation.md),
[crypto-agility assessment](../docs/project/crypto-agility.md),
[gap register](../docs/project/quality-audit.md) and
[pinned CI record](../docs/project/ci-status.md).
