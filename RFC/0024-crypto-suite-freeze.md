# RFC 0024 — Crypto Suite Compatibility Baseline and Agility

| Field | Value |
| --- | --- |
| Status | Accepted; amended by maintainer direction on 2026-12-03 |
| Original author/date | SMO Architecture, 2026-07-15 |
| Amendment | Preserve algorithm-independent composition; replace the Stage-based expansion freeze with a compatibility baseline |
| Relationship to RFC 0009 | Updates its historical suite IDs and implementation choices; preserves its algorithm-agnostic runtime goal |
| Implementation | Partial at `d4fd81b`; see [AGL-01](../docs/project/crypto-agility.md) |

The historical filename remains stable. The [pre-amendment document](https://github.com/diofteso/smoframework/blob/d4fd81b792e7ae4eafbdd9506701d8bc8a5c43c6/RFC/0024-crypto-suite-freeze.md)
records the former Stage 1–2 freeze. This amendment follows the maintainer's
explicit request to restore the original replacement goal; it does not claim
that implementation satisfies that goal or accept unspecified APIs.

## Problem and amendment

The original three-suite limit reduced implementation scope while modules were
being assembled. It must not become an architectural prohibition on replacing
cryptography or require applications to know the selected primitives.

The former rules prohibiting new suites until Stage 3 and algorithms outside the
initial three are withdrawn. The implemented suites become the **compatibility
baseline**, not an exhaustive lifetime list. New profiles still need reviewed
semantics, an ID, implementation evidence and migration rules. Removing a Stage
restriction does not enable arbitrary unreviewed providers.

The original goal from [RFC 0009](./0009-crypto-provider.md) remains: callers use
cryptographic operations through explicit contexts; application/runtime logic
does not branch on ML-KEM, ML-DSA, Ed25519 or a concrete crypto library.
Later constraints must name their scope and trade-offs rather than silently
replacing that goal. A later RFC number is not evidence of architectural validity.

## Existing compatibility baseline

| Suite ID | Name | Hash | Signing | AEAD | KEM |
| --- | --- | --- | --- | --- | --- |
| 1 | Classical | SHA-256 | Ed25519 | XChaCha20-Poly1305 | X25519 |
| 2 | Modern | BLAKE3-256 | Ed25519 | XChaCha20-Poly1305 | X25519 |
| 3 | PurePQC | BLAKE3-256 | ML-DSA-65 | XChaCha20-Poly1305 | ML-KEM-768 |

These IDs and algorithm meanings remain unchanged. Suite 2 is not a
PQ/traditional hybrid despite the historical `kSuiteHybridPQC` C++ name.
RFC 0009's earlier ID map must not be restored over these IDs.

This table is not a blanket specification of every deployed byte. The source
assessment records packet nonce construction and HKDF-SHA256 behavior differing
from some archived descriptions. Resolve each discrepancy with a compatibility
decision and fixtures before changing derived keys or encodings.
Recovery's Argon2id/AES-256-GCM domain remains separate from mesh suites.

## Required boundaries

1. **Composition chooses; operations execute.** Composition supplies an eligible
   cryptographic profile/context. Runtime and domain code consume operation
   contracts rather than concrete algorithm classes or library names.
2. **Describe compatibility explicitly.** A profile defines primitive parameters,
   encodings, key/signature/tag/nonce geometry and KDF/domain-separation rules.
   A backend implements that contract. Algorithm-specific details belong behind
   the crypto boundary, including metadata needed by bounded codecs.
3. **Separate replacement types.** A backend implementing identical semantics may
   retain the profile ID after conformance/interoperability checks. A different
   algorithm, parameterization, combiner or key schedule needs an explicitly
   versioned profile/ID. Never silently redefine an existing ID.
4. **Keep keys/context bound.** Key, issuer and active-session references must
   identify the profile needed to interpret them. A default change must not
   reinterpret existing key/certificate bytes or in-flight sessions.
5. **Preserve ownership.** Active contexts retain their operation/provider
   dependencies. Compiled startup registration is the initial direction;
   dynamic loading/unloading needs its own ABI, lifecycle and drain contract.
6. **Negotiate under policy.** Peer compatibility is constrained by explicit local
   eligibility/deprecation policy. IDs are not a security ranking. Binding,
   rejection and transition semantics need review before negotiation changes.

The current `uint16_t` C++ ID and one-byte packet ID are distinct representations.
New IDs must fit the applicable wire version and be validated without truncation.
A wider format needs explicit versioning/migration. This amendment changes no
wire layout, enables no new ID in code and relaxes no parser or policy check.

## Evolution and migration

A new profile proposal must state its purpose, reference specification, parameter
set, backend versions, encodings, bounds and compatibility. It must define key
creation, issuer/profile resolution, historical verification, new issuance and
effects on existing sessions. Retirement and restart/interrupted migration need
explicit behavior; ordinary key rotation is not algorithm migration evidence.
Old verification and new issuance sets may differ during transition.

Do not implement cryptography solely from an algorithm idea or compose a custom
hybrid without a reviewed construction. Future profile support is a capability,
not an instruction to select a new algorithm today.

## Implementation work and acceptance

At the reviewed source, provider tables and registered-suite tests exist, but
packet crypto calls concrete primitives, codecs know signature sizes, daemon
paths choose suite 3, the registry borrows pointers, and session/KDF assumptions
remain fixed. These are implementation gaps against the restored goal, recorded
in [AGL-01](../docs/project/crypto-agility.md).

1. Characterize current bytes/call paths and establish the authoritative
   profile/operation boundary before moving responsibilities.
2. Remove concrete primitive imports from application/packet consumers through
   that boundary. Preserve current profile meanings and wire output during
   extraction; verify the selected context reaches the actual operations.
3. Reconcile registry, selection, codec geometry, key lifetime and persistence.
   Expanding a numeric registry limit does not complete algorithm agility.
4. Verify real provider conformance/known-answer tests, same-profile cross-backend
   operation, different-size profiles, unsupported-peer rejection, retained wire
   fixtures and migration/restart on native Linux and Windows.
5. Record source, CI and limitations. Test doubles characterize routing/lifetime;
   they do not establish cryptographic security.

## Primitive and dependency notes

The baseline's shared XChaCha20-Poly1305 reduces integration variety. A longer
nonce does not make nonce reuse safe: a key/nonce pair must not be reused.
See the [construction documentation](https://libsodium.gitbook.io/doc/secret-key_cryptography/aead/chacha20-poly1305/xchacha20-poly1305_construction).
The earlier blanket algorithm rankings and nonce-misuse-resistance claim are
withdrawn; they do not justify excluding future profiles.

Use the maintained [dependency/provenance register](../docs/project/third-party.md)
and `third_party/dependencies.json` for actual versions/licenses. A historical
RFC table does not replace source/build-specific attribution or security review.

See [NIST's crypto-agility guidance](https://csrc.nist.gov/pubs/cswp/39/upd1/considerations-for-achieving-crypto-agility/final)
for operational considerations. Acceptance restores design direction, not a
claim of completed replacement or hot unloading.
