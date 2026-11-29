# Third-party and license review

Reviewed **2026-11-29**. This page records source and license evidence; it is not
a declaration that every release artifact has completed redistribution review.

## Scope

The [dependency register](https://github.com/diofteso/smoframework/blob/main/third_party/dependencies.json)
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

The [helper provenance trace](./helper-provenance.md) records introduction
commits, file identities and actual Internet/upstream comparisons. No exact
external source citation was recovered within the searched scope. The maintainer
chose removal: both old helpers are retired from the current tree/build and
recorded in `retiredDependencies`. Newly authored Apache-2.0 project modules in
`tooling/platform` replace them. Their [Linux/Windows contracts and verification](../development/platform-helpers.md)
are separate from the unresolved historical origin; native helper CI passes at
[`87efa67`](https://github.com/diofteso/smoframework/actions/runs/46285743907).

The corrected BLAKE3 and Monocypher expressions preserve the dual-license options
in their upstream texts. SQLite's deliverable library is dedicated to the public
domain; it is not relabeled as MIT or Apache. See
[SQLite's own explanation](https://www.sqlite.org/copyright.html).

## CMake and system dependencies

| Component | Declared ref | Evidence / follow-up |
| --- | --- | --- |
| Xlib (optional Linux clipboard) | Installed headers; runtime `libX11.so.6` | External system package, dynamically loaded; not vendored. Capture exact package versions/terms for release evidence; no-X11 build is supported |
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
confirmed the unresolved helpers were built/distributed, selected implementation
attribution needed review, and the old RPM shipped upstream test/benchmark
headers. The bounded LIC-04 repair is now verified at `5f7a2cf`: [Fedora 39/40
install checks](https://github.com/diofteso/smoframework/actions/runs/46236709754)
reject those development artifacts and validate all 18 known notice-copy hashes
against the producing source. This does not establish complete component-by-component
legal coverage. Track LIC-01 through LIC-04 in the [gap register](./quality-audit.md).

1. Keep the fresh clipboard/editor behavior and scoped attribution gates active.
   Native Linux/Windows checks pass at `87efa67`; Linux runtime and Fedora 39/40
   package integration pass at `6ef8284` (LIC-02 closed for current distribution).
2. Preserve the retired helpers' unresolved historical provenance without relabeling
   old files or treating replacement as proof of their original source/grant.
3. Compare SQLite's complete vendored set to the recorded upstream release and
   record any local patches.
4. Verify liboqs feature selection, then assemble the applicable selected
   algorithm licenses and any NOTICE files for the actual package.
5. Capture the exact system OpenSSL version and build provenance for each release.
6. Verify binary/source packages carry required notices and licenses. Documentation
   copies alone do not establish CPack redistribution completeness.

License copies and hashes are maintained in
[`third_party/licenses/`](https://github.com/diofteso/smoframework/tree/main/third_party/licenses)
and [the notice file](https://github.com/diofteso/smoframework/blob/main/THIRD_PARTY_NOTICES.md).
