# Third-party and license review

Reviewed **2026-11-29**. This page records source and license evidence; it is not
a declaration that every release artifact has completed redistribution review.

## Scope

The [dependency register](https://github.com/D-O-T-Solutions/smoframework/blob/main/third_party/dependencies.json)
covers directly declared CMake dependencies, vendored components, external OpenSSL
and direct documentation tooling, plus the unconfigured Wasmtime reference in
the incomplete WASM source. The npm lockfile records the docs toolchain's
transitive versions. This is not a complete binary SBOM or a vulnerability audit.

## Vendored components

| Component | Observed version | License evidence | Provenance |
| --- | --- | --- | --- |
| BLAKE3 | 1.3.3 | Apache-2.0 OR CC0-1.0 | All 14 vendored C/header/assembly files match the 1.3.3 upstream tag after LF normalization |
| Monocypher | 4.0.2 | BSD-2-Clause OR CC0-1.0 | Both vendored source/header files match upstream 4.0.2 after LF normalization; the source itself says `__git__` |
| SQLite | 3.46.0 | Public-domain dedication in source/upstream | Version and Fossil check-in observed in amalgamation; full upstream byte comparison remains pending |
| Clipboard helper | Unversioned | `clipboard.cpp` says SPDX MIT | Author/upstream and standalone copyright/license text not established |
| Readline-compatible helper | Unversioned | No standalone license/provenance header found | Origin must be confirmed; do not infer GNU Readline/GPL just from the name |

The [helper provenance trace](./helper-provenance.md) records introduction
commits, file identities and actual Internet/upstream comparisons. No exact
external source citation was recovered within the searched scope; LIC-02 stays
open. Both helpers are already built; the readline-compatible helper is a minimal
stub whose history/key-binding functions do not establish full readline behavior.

The corrected BLAKE3 and Monocypher expressions preserve the dual-license options
in their upstream texts. SQLite's deliverable library is dedicated to the public
domain; it is not relabeled as MIT or Apache. See
[SQLite's own explanation](https://www.sqlite.org/copyright.html).

## CMake and system dependencies

| Component | Declared ref | Evidence / follow-up |
| --- | --- | --- |
| liboqs | `0.16.0`, gated by `WITH_PQC` | MIT generally; algorithm/submodule-specific terms also apply. Single wrapper declaration; review selected algorithm licenses |
| yaml-cpp | `yaml-cpp-0.7.0` | MIT text copied from that tag |
| fmt | `11.0.2` | Upstream permissive license text includes its project-specific exception; preserve exact text |
| spdlog | `v1.14.1` | MIT text copied from that tag |
| simdjson | `v3.10.1` | Apache-2.0 text copied from that tag |
| GoogleTest | `v1.14.0` | BSD-3-Clause text copied from that tag |
| Google Benchmark | `v1.8.3` | Apache-2.0 text copied from that tag |
| Catch2 | `v3.5.3` | BSL-1.0 text copied from that tag |
| OpenSSL | System package, minimum 3 | Exact installed version/provenance depends on build environment; collect its version-specific license/notices for binary releases |
| Wasmtime | Not configured | Incomplete WASM source includes `wasmtime.h`; no version, dependency declaration or SDK integration is present. Resolve provenance/version/license when recovering that work |

Some test/benchmark libraries are currently fetched unconditionally. “Build/test”
in the register describes intended use, not a guarantee of conditional download.
No dependency versions are upgraded by this repository reorganization.

## Documentation tooling

Previous/next page controls use two SVGs from **Lucide 0.468.0**, copied unchanged
from the upstream tag. Its ISC license includes the upstream Feather (MIT)
attribution. The assets are bundled locally with the site; no icon CDN or backend
is required. Their hashes and license are in the dependency register.

VitePress is pinned to `1.6.4`; its upstream license is MIT. `docs/package-lock.json`
pins the transitive graph. The build emits a toolchain attribution bundle from the
installed packages and links it from the published site. It covers the full docs
toolchain, not just a claim about exactly which packages were bundled into browser JS.

The YAML parser is pinned to `yaml@2.8.2` (ISC) for structural validation of the
GitHub Issue/Discussion forms. It is a documentation/maintenance tool, not a runtime
dependency of the Linux CLI.

The full-document library uses `markdown-it@15.0.3` and `sanitize-html@2.18.2`
(both MIT) during the build. Their versions, exact installed-package license
copies and hashes are recorded in the dependency register.

The published [documentation toolchain notices](/THIRD_PARTY_NOTICES.txt) accompany
the site build. In the source checkout, run the production build to generate them.

## Release blockers and next actions

The [first scoped audit](./audit-2026-11-29.md#licensing-and-artifact-evidence)
confirms the unresolved helpers are built/distributed, selected implementation
attribution still needs review, and the RPM also ships upstream test/benchmark
headers. Current artifact notice checks establish top-level file presence, not
complete component-by-component coverage. Track LIC-01 through LIC-04 in the
[gap register](./quality-audit.md).

1. Confirm clipboard helper authorship/upstream and the intended MIT grant. The SPDX
   tag alone is the evidence currently present; no author or grant is invented here.
2. Confirm the readline-compatible helper's origin and license. If project-owned,
   record that explicitly with author approval; otherwise preserve upstream terms
   or replace it through a reviewed change.
3. Compare SQLite's complete vendored set to the recorded upstream release and
   record any local patches.
4. Verify liboqs feature selection, then assemble the applicable selected
   algorithm licenses and any NOTICE files for the actual package.
5. Capture the exact system OpenSSL version and build provenance for each release.
6. Verify binary/source packages carry required notices and licenses. Documentation
   copies alone do not establish CPack redistribution completeness.

License copies and hashes are maintained in
[`third_party/licenses/`](https://github.com/D-O-T-Solutions/smoframework/tree/main/third_party/licenses)
and [the notice file](https://github.com/D-O-T-Solutions/smoframework/blob/main/THIRD_PARTY_NOTICES.md).
