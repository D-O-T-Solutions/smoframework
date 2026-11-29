# Reconstructing the project history

Reviewed **2026-11-29**. Baseline `ac67a0b` contains **220 commits**, including
**94 after the latest published tag, v0.0.2**. Dates below use recorded commit
timestamps (UTC+07:00). Commit messages describe work recorded by the author;
they are not fresh test or conformance results.

## Where the project actually stopped

The useful description is **unreleased Linux development after v0.0.2, with
unfinished WASM integration**. The last worklog label is `v0.0.8-W4`; the build
metadata still says `0.0.5`. There is no v0.0.3–v0.0.8 tag to establish releases.

The last commit adds only three files:

- `compiler/wasm/wasm_emitter.cpp`
- `core/runtime/wasm/wasm_runtime.cpp`
- `core/runtime/wasm/wasm_host_functions.cpp`

They include headers absent from the Git tree, including `wasm_emitter.hpp`,
`wasm_runtime.hpp`, `wasm_host_functions.hpp` and `wasm_host_function_names.hpp`.
No CMake source list references the three implementation files. That establishes
an incomplete committed integration, not a delivered WASM SDK. **Inference:**
additional work may remain uncommitted on the original Linux machine; check its
working tree before discarding any files there.

## Timeline from Git

| Date | Work recorded | Evidence |
| --- | --- | --- |
| 2026-07-15 | Initial architecture, identity/enrollment and crypto/contract design | [84188b0](https://github.com/D-O-T-Solutions/smoframework/commit/84188b0), [535e5c0](https://github.com/D-O-T-Solutions/smoframework/commit/535e5c0) |
| 2026-07-16–20 | CLI/runtime, networking, enrollment, contracts and protocol/test work | [e98c7c1](https://github.com/D-O-T-Solutions/smoframework/commit/e98c7c1), [1ecd833](https://github.com/D-O-T-Solutions/smoframework/commit/1ecd833) |
| 2026-07-20 | `v0.0.1-rc` tag at `edce51b` | [Tag](https://github.com/D-O-T-Solutions/smoframework/tree/v0.0.1-rc) |
| 2026-07-28–29 | Anti-entropy, readiness, replay/observability and CI cleanup; `v0.0.2` tag | [e5d3bdc](https://github.com/D-O-T-Solutions/smoframework/commit/e5d3bdc), [928aea4](https://github.com/D-O-T-Solutions/smoframework/commit/928aea4) |
| 2026-08-11–15 | Commits labeled v0.0.3–v0.0.7: deployment/network commands, trust/recovery | [0dc1f02](https://github.com/D-O-T-Solutions/smoframework/commit/0dc1f02), [655b12e](https://github.com/D-O-T-Solutions/smoframework/commit/655b12e), [593c27c](https://github.com/D-O-T-Solutions/smoframework/commit/593c27c) |
| 2026-09-17 | G3 packet-authentication, AEAD and replay wiring | [fa86122](https://github.com/D-O-T-Solutions/smoframework/commit/fa86122), [fa24c7b](https://github.com/D-O-T-Solutions/smoframework/commit/fa24c7b), [92be42f](https://github.com/D-O-T-Solutions/smoframework/commit/92be42f) |
| 2026-09-20–21 | NodeRuntime and service decomposition, heartbeat and CLI repairs | [8bbd8aa](https://github.com/D-O-T-Solutions/smoframework/commit/8bbd8aa), [7600802](https://github.com/D-O-T-Solutions/smoframework/commit/7600802), [b2531b7](https://github.com/D-O-T-Solutions/smoframework/commit/b2531b7) |
| 2026-09-21–23 | STUN/hole punching/relay/ICE, WAN tests, observability, Docker/RPM, benchmarks, recovery | [b0ae4ef](https://github.com/D-O-T-Solutions/smoframework/commit/b0ae4ef), [dadcc17](https://github.com/D-O-T-Solutions/smoframework/commit/dadcc17), [7cd867f](https://github.com/D-O-T-Solutions/smoframework/commit/7cd867f) |
| 2026-09-23–24 | Session crypto, policy/runtime service wiring and serialization work | [3fba54b](https://github.com/D-O-T-Solutions/smoframework/commit/3fba54b), [33fcb9e](https://github.com/D-O-T-Solutions/smoframework/commit/33fcb9e), [dd52d81](https://github.com/D-O-T-Solutions/smoframework/commit/dd52d81) |
| 2026-09-26–27 | ICE/TURN, federation, channels, NextAction, async plans, governance and authority keys | [1c9b2d1](https://github.com/D-O-T-Solutions/smoframework/commit/1c9b2d1), [4115db8](https://github.com/D-O-T-Solutions/smoframework/commit/4115db8), [17776c9](https://github.com/D-O-T-Solutions/smoframework/commit/17776c9), [dba1c87](https://github.com/D-O-T-Solutions/smoframework/commit/dba1c87) |
| 2026-10-01 | Three WASM implementation files; commit label `v0.0.8-W4` | [ac67a0b](https://github.com/D-O-T-Solutions/smoframework/commit/ac67a0b) |
| 2026-11-29 | Repository/docs foundation, dependency evidence and recovery roadmap | Current [status](./status.md) and [roadmap](./roadmap.md) |

The September plans reuse labels such as v0.0.4 and v0.0.5 for work after August
commits already named v0.0.7. This is why those labels cannot be reconstructed into
a reliable release sequence just by sorting version-like strings.

## Release and metadata drift

- `v0.0.1-rc` is an annotated tag; `v0.0.2` is a lightweight tag and has the sole
  published GitHub release observed in this audit.
- `CMakeLists.txt`, RPM metadata and some workflow/image references contain `0.0.5`.
- The old RPM changelog contains 2024 dates, while this repository's initial commit
  is in July 2026. Those entries are not accepted as historical release evidence.
- No new tag is manufactured to fill these gaps. Future releases follow the
  [versioning policy](./versioning.md).

## Resume in a controlled order

1. On the original Linux machine, inspect `git status --short --untracked-files=all`
   and preserve useful missing WASM headers/build configuration before cleanup.
2. Repair the Linux build/CI failures listed in [CI findings](./ci-status.md).
3. Reconcile the incomplete WASM work with what is actually available on both machines.
4. Choose the next release number from validated scope, then align version metadata,
   changelog and the tag on the same tested commit.

The full commit/tag inventory is stored in `docs/project/history-evidence.json`.
Regenerate it with `node scripts/rebuild-history.mjs`; the historical baseline is
pinned, so later repository cleanup does not rewrite the reconstructed evidence.
