# CI findings and next fixes

Reviewed **2026-11-29** while reorganizing the repository. Documentation checks and
runtime/package checks have separate results. Green docs checks establish that the
site and repository checks work; they do not establish runtime correctness.

## Why so many failed runs appeared

The old workflows ran runtime, benchmark, Docker and RPM jobs on every docs push.
Docker/RPM lacked cancellation groups, and `RPM Install Test` ran after every
completed RPM workflow, including failed and cancelled builds with no artifact.
Its download step also omitted the producing workflow's run ID.

The repository foundation adds filters for known documentation-only paths,
concurrency for superseded packaging runs, and a guard that permits automatic RPM
installation tests only after a successful same-repository `main` push build.
Cross-workflow downloads now identify that producing run explicitly. Manual RPM
tests require a URL. These trigger changes take effect on the default branch after merge.

Runtime CI's aggregate status now fails if a required build, sanitizer, lint or
coverage job fails, rather than showing a successful summary for failed jobs.

## Runtime and package failures still to repair

| Area | Observed failure | Concrete next step |
| --- | --- | --- |
| Linux release linker | `Delta::serialize()` and `Delta::deserialize()` undefined in `smo_pct` | `core/network/sync/sync_backend.cpp` defines them but is missing from the `smo_core` source list in `core/network/CMakeLists.txt`; add it and rerun protocol tests |
| Coverage configure | `core/runtime/CMakeLists.txt` references missing `test/test_next_actions.cpp` | Consolidate with the real `tests/unit/core/runtime/test_next_actions.cpp` target registered in `tests/CMakeLists.txt`; do not replace it with a placeholder |
| Docker runtime image | `RUN mkdir ...` fails in the distroless stage | Prepare directories/ownership in the builder and copy into the shell-free runtime image; verify dynamic dependencies and the resulting container |
| Lint | Existing clang-format failures | Review a dedicated formatting change against the pinned formatter; rerun lint without suppressing its failures |
| RPM installation | Missing `smo-rpm-f39/f40` artifacts | Trigger/run-ID guards are fixed here; successful RPM build/install validation is still required |
| Dependency configuration | Conflicting/unconditional liboqs declarations | Consolidate version and feature gating, then check PQC ON/OFF in fresh Linux builds |

Baseline evidence: [Linux CI](https://github.com/D-O-T-Solutions/smoframework/actions/runs/45005163135),
[Docker failure](https://github.com/D-O-T-Solutions/smoframework/actions/runs/46215100701),
[RPM artifact failure](https://github.com/D-O-T-Solutions/smoframework/actions/runs/46215540252).

These fixes form phase 1 of the [roadmap](./roadmap.md). Native Windows work starts
from a recovered Linux baseline and explicit platform boundaries.
