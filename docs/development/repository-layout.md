# Repository layout

The first reorganization establishes documentation and artifact boundaries while
keeping C++ source/include paths stable. The build graph still follows the root
`CMakeLists.txt`; a directory name alone does not make a module a supported SDK.

```text
smoframework/
  cmd/                 Linux CLI entry points
  core/                Runtime, identity, networking and domain services
  protocol/            Packet, signing, encryption and replay machinery
  contract/            Contract definitions, kernel and registry layer
  transport/           Higher-level transport layer
  storage/             Domain storage providers
  compiler/            Intent/SMIR compiler and WASM emitter work
  runtime/             Scheduling/execution modules; distinct from core/runtime
  providers/           Cryptographic suite implementations
  acl/ trust/          Policy and trust modules
  sdk/ plugins/        Experimental extension interfaces
  tooling/             Runtime tooling libraries
  tests/ bench/        Correctness and performance checks
  examples/            Examples; validate against current code before reuse
  third_party/         Vendored source, dependency register and license evidence
  cmake/ packaging/    Build and distribution configuration
  deployments/         Deployment/demo environments
  scripts/             Operational and repository-maintenance scripts
  RFC/                 Stable historical design filenames + index
  docs/
    guide/             Product concepts and architecture
    development/       Setup, workflow, repository and docs maintenance
    api/               Source-backed API navigation and maturity notes
    project/           Current status, roadmap and dependency review
    design/            RFC workflow and historical RFC register
    decisions/         Accepted repository/engineering decisions
    templates/         RFC and handoff templates
    archive/           Historical plans, specification, discussions and reference source
    .vitepress/        Documentation site configuration and theme
  .github/workflows/   Existing runtime CI/CD + documentation checks/Pages
```

## Generated artifacts

`build-test/` and `build-no-asan/` previously contributed 5,858 tracked files.
They are now ignored and removed from the index. The inherited local build trees
were moved to `D:\LIB\smoframework\legacy-backup` during root cleanup. Git history
is preserved, so a full clone still contains historical
objects; no history rewrite is part of this work.

Use `build/` or `out/<platform>-<compiler>/` for local runtime output. Never share
CMake caches, `_deps`, binaries, or absolute toolchain paths between machines.
Docs cache/output and `node_modules` are ignored too.

## Historical paths

Plans, discussions, the old monolithic specification and unused reference source
moved into `docs/archive/`; `docs/archive/migrations.json` records their provenance.
Obsolete root `ARCHITECTURE.md`, `ARCHITECTURE_SUMMARY.md` and `IMPLEMENT.md`
pointers were removed. Personal root test scripts are historical material under
`docs/archive/manual/`; they are not the active test suite. RFC filenames remain
stable. The current [specification index](../design/specification.md) explains the
design/evidence boundary. Standard root files such as README, CHANGELOG, LICENSE,
NOTICE and CONTRIBUTING remain easy to find.

## Future source moves

Do not introduce a cosmetic `src/` migration while CI is red. Phase 2 introduces
explicit OS boundaries; phase 4 determines public libraries and internal layers.
Any later source move must update includes, CMake, tests, examples, packaging and
docs together, and pass Linux CI before a second move is made.
