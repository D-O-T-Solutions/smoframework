# Crypto agility assessment

Reviewed **2026-12-03** against public source
[`d4fd81b792e7ae4eafbdd9506701d8bc8a5c43c6`](https://github.com/diofteso/smoframework/commit/d4fd81b792e7ae4eafbdd9506701d8bc8a5c43c6).
This is a source/design assessment, not a new cryptographic security evaluation.
The maintainer requires future algorithm changes without rewriting application
and runtime logic. Implementation is tracked as AGL-01 in the [gap register](./quality-audit.md).

## Current conclusion

SMO has useful provider indirection and suite-tagged data, but has not established
end-to-end algorithm agility or dynamic cryptographic plugin unloading.

| Operation | Evidence | Current assessment |
| --- | --- | --- |
| Route through a provider | `core/crypto/impl.hpp` hash/AEAD/KEM/signer function tables | Implemented abstraction; some active paths still call concrete primitives |
| Register compiled providers | `core/crypto/registry.hpp/.cpp`, `providers/` | Three frozen IDs, borrowed provider pointers, duplicate registration rejected |
| Replace a backend for the same algorithms | Function tables separate many callers from implementation | Source/build seam exists; cross-backend conformance and byte compatibility still need verification |
| Add different algorithms or parameter sizes | Registry bounds, codec lengths, fixed session/AEAD/KDF paths, daemon defaults | Coordinated code/design changes required today |
| Load/unload a crypto DLL/shared library | Static CMake targets; registry and sessions borrow provider objects | No loader, versioned ABI or safe-unload lifecycle implemented |
| Migrate an operating mesh | Suite metadata in some records; no validated mixed-suite migration walkthrough identified | Unproven; same-suite key rotation is insufficient evidence |

## Design history

[RFC 0009](../../RFC/0009-crypto-provider.md) proposed suite-selected primitives,
opaque keys and explicit RNG injection with an earlier suite ID map.
[RFC 0024](../../RFC/0024-crypto-suite-freeze.md) originally superseded its ID/API
map and froze three suites for Stage 1–2. The implementation at the reviewed SHA
enforces that restriction through `kSuiteMin = 1` / `kSuiteMax = 3`; it was not an
accidental guard. Following explicit maintainer direction, the 2026-12-03
amendment retains existing IDs as a compatibility baseline and withdraws the
Stage-based expansion prohibition. Its algorithm-independent composition goal
is accepted direction; the implementation gaps below remain unresolved.

The constant `kSuiteHybridPQC` names suite 2, but RFC 0024 and its implementation
describe an Ed25519/X25519 modern suite, not a PQ/traditional hybrid. The archived
[specification](../archive/specification/SPEC.md), section 6.6, describes mutual
suite selection and contradictory packet-versus-handshake ID placement. Current
packets carry a one-byte suite ID, while the C++ provider ID is `uint16_t`.
The amended contract preserves current IDs and requires each further protocol
change to reconcile these records without silently redefining an existing ID.

## Coupling observed in source

| Boundary | Source | Replacement implication |
| --- | --- | --- |
| Provider lifetime | Registry stores `const CryptoProvider*`; no removal API; SecureSession receives `const CryptoProvider&` | Static lifetimes work today; unloading needs ownership and active-session pinning first |
| Product selection | `core/runtime/node_runtime.cpp` selects `kSuitePurePQC` in daemon/CLI paths | Registering another provider does not select it for the product |
| Concrete PQ implementations | `mldsa_provider.hpp` selects ML-DSA-65; `mlkem_provider.hpp` selects ML-KEM-768 | Concrete providers may select algorithms; their callers must avoid depending on those choices |
| Packet geometry | `protocol/packet/packet.cpp::expected_auth_length` knows 64/3309-byte signatures and a 16-byte AEAD tag | A new signature/tag geometry needs a descriptor/codec contract beyond a function-table replacement |
| Data-plane primitives | `protocol/packet/packet_crypto.cpp` directly calls XChaCha20 and BLAKE3 | The packet path is not fully provider-selected; all three frozen suites currently share that AEAD |
| Session/KDF | `secure_session.hpp/.cpp` uses fixed key/nonce geometry; `kdf/hkdf.cpp` directly uses HMAC-SHA256 | A different profile needs an explicit compatible key schedule. Do not silently change derived-key bytes to match an old document |
| Persisted key/certificate context | Identity JSON has a suite ID; Certificate carries key/signature bytes and receives an external signer/provider | Mixed-suite migration needs defined issuer/profile resolution, reissuance and persistence versioning |
| RNG abstraction | MLDSA/MLKEM providers accept `RngRef` but invoke liboqs operations without using that argument | API-level RNG injection does not establish control of the backend RNG |

Certificate metadata alone is not a verdict on verification correctness: an
external mesh/issuer context can select a signer. That context must be specified
before mixed-suite migration is supported. This assessment changes no admission,
certificate verification, KDF, algorithm or wire behavior; private security
triage remains separate.

## Required contract and verification

1. Implement the amended RFC 0024 boundary with immutable suite/profile IDs and
   explicit enable/retire policy. Backend replacement differs from algorithm
   replacement. Numerically larger IDs do not constitute a security ranking.
2. Establish one authoritative descriptor/operation boundary for parameters,
   encoding, signature/tag/nonce/key geometry and KDF. Move concrete assumptions
   behind it while preserving current IDs and wire bytes in the first extraction.
3. Select eligible profiles through explicit application/session policy and peer
   compatibility. Specify authenticated binding and rejection behavior before
   implementing negotiation changes.
4. Define issuer/key/profile references, historical verification, reissuance and
   persisted-state migration, including interruption/restart and existing sessions.
   Allowed old verification and new issuance sets may differ during a transition.
5. Start with compiled providers and controlled startup selection. Dynamic loading
   requires a separately specified ABI, ownership and drain/unload contract.
6. Verify real provider conformance/known-answer tests, cross-backend operation,
   differing-size profiles, wire fixtures, incompatible-peer rejection, migration
   and native Linux/Windows interoperability. Test doubles prove routing/lifetime
   behavior only, not cryptographic correctness.

Current `test_crypto.cpp` exercises concrete primitives. PCT-027 in
`tests/unit/protocol/test_pct.cpp` exercises token operations across registered
suites. These are useful checks, but do not demonstrate a fourth algorithm
family, dynamic unloading or live mixed-suite mesh migration. Core/TCP CI does
not close AGL-01.

## Research context

The maintainer supplied a [DEV article](https://dev.to/sebbasstian/ml-kem-co-con-an-toan-sau-phat-hien-cua-anthropic-ve-mat-ma-lattice-khong-452k)
about recent lattice research. Primary assessments by [CIRG, 2026-11-30](https://cirg.org/statements/1/)
and [NCSC, 2026-12-01](https://www.ncsc.gov.uk/news/ncsc-statement-on-recent-post-quantum-cryptography-research)
do not identify a practical break of deployed ML-KEM/ML-DSA parameters from that
result. They recommend continuing PQC migration while preparing for cryptographic
change. This is not a permanent security guarantee.

[NIST CSWP 39upd1](https://csrc.nist.gov/pubs/cswp/39/upd1/considerations-for-achieving-crypto-agility/final)
provides broader crypto-agility guidance. This assessment does not choose a new
algorithm, silently redefine suite 3 or treat a suite name as a hybrid construction.
