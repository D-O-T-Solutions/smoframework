# Third-party notices

SMO project code is licensed under Apache-2.0. External components retain their
own terms. This register documents observed dependencies and preserves upstream
license texts; unresolved provenance and release-packaging work is tracked in
[the review](docs/project/third-party.md). It is not a complete binary SBOM.

## BLAKE3

- Version/ref: 1.3.3
- Delivery / scope: vendored / runtime
- License evidence: Apache-2.0 OR CC0-1.0
- Upstream: [BLAKE3](https://github.com/BLAKE3-team/BLAKE3)
- Exact upstream license text: [third_party/licenses/blake3.txt](third_party/licenses/blake3.txt)

## Monocypher

- Version/ref: 4.0.2
- Delivery / scope: vendored / runtime
- License evidence: BSD-2-Clause OR CC0-1.0
- Upstream: [Monocypher](https://github.com/LoupVaillant/Monocypher)
- Exact upstream license text: [third_party/licenses/monocypher.txt](third_party/licenses/monocypher.txt)

## SQLite

- Version/ref: 3.46.0
- Delivery / scope: vendored / runtime
- License evidence: Public-domain dedication
- Upstream: [SQLite](https://www.sqlite.org/)
- [Upstream licensing explanation](https://www.sqlite.org/copyright.html)

sqlite3.c records Fossil 96c92aba00c8375bc32fafcdf12429c58bd8; full upstream comparison pending

## Retired local helpers

The former `third_party/clipboard` and `third_party/readline` sources were removed
from the current tree and build on 2026-11-29. Their original provenance remains
unresolved in Git history; see [the bounded trace](docs/project/helper-provenance.md)
and `retiredDependencies` in the dependency register. No retroactive licensing
claim is made for those old sources.

The replacement modules in `tooling/platform` are newly authored project code
under Apache-2.0, attributed to Nguyen Duc Canh and Distributed Offensive
Technology Solutions. They do not provide or embed GNU Readline.

## Optional system Xlib

The Linux clipboard backend uses installed Xlib headers and dynamically loads
the system's `libX11.so.6`. SMO does not vendor or package this library or its
headers. Applicable terms and exact versions must be captured from the system
package when preparing a release environment. The backend can be disabled with
`SMO_HELPERS_WITH_X11=OFF`; [behavior and limits](docs/development/platform-helpers.md)
are documented separately.

## liboqs

- Version/ref: 0.16.0
- Delivery / scope: FetchContent / runtime-pqc
- License evidence: MIT; subcomponents have additional terms
- Upstream: [liboqs](https://github.com/open-quantum-safe/liboqs)
- Exact upstream license text: [third_party/licenses/liboqs.txt](third_party/licenses/liboqs.txt)

Declared once in `third_party/liboqs/CMakeLists.txt`, enabled only with `WITH_PQC=ON`.
This retains the version already selected by the enabled baseline build. Selected
algorithm license bundle review remains pending.

## yaml-cpp

- Version/ref: yaml-cpp-0.7.0
- Delivery / scope: FetchContent / runtime
- License evidence: MIT
- Upstream: [yaml-cpp](https://github.com/jbeder/yaml-cpp.git)
- Exact upstream license text: [third_party/licenses/yaml-cpp.txt](third_party/licenses/yaml-cpp.txt)

## fmt

- Version/ref: 11.0.2
- Delivery / scope: FetchContent / runtime
- License evidence: MIT with upstream exception
- Upstream: [fmt](https://github.com/fmtlib/fmt.git)
- Exact upstream license text: [third_party/licenses/fmt.txt](third_party/licenses/fmt.txt)

## spdlog

- Version/ref: v1.14.1
- Delivery / scope: FetchContent / runtime
- License evidence: MIT
- Upstream: [spdlog](https://github.com/gabime/spdlog.git)
- Exact upstream license text: [third_party/licenses/spdlog.txt](third_party/licenses/spdlog.txt)

## simdjson

- Version/ref: v3.10.1
- Delivery / scope: FetchContent / runtime
- License evidence: Apache-2.0
- Upstream: [simdjson](https://github.com/simdjson/simdjson.git)
- Exact upstream license text: [third_party/licenses/simdjson.txt](third_party/licenses/simdjson.txt)

## GoogleTest

- Version/ref: v1.14.0
- Delivery / scope: FetchContent / build-test
- License evidence: BSD-3-Clause
- Upstream: [GoogleTest](https://github.com/google/googletest.git)
- Exact upstream license text: [third_party/licenses/googletest.txt](third_party/licenses/googletest.txt)

## Benchmark

- Version/ref: v1.8.3
- Delivery / scope: FetchContent / build-benchmark
- License evidence: Apache-2.0
- Upstream: [Benchmark](https://github.com/google/benchmark.git)
- Exact upstream license text: [third_party/licenses/benchmark.txt](third_party/licenses/benchmark.txt)

## Catch2

- Version/ref: v3.5.3
- Delivery / scope: FetchContent / build-test
- License evidence: BSL-1.0
- Upstream: [Catch2](https://github.com/catchorg/Catch2.git)
- Exact upstream license text: [third_party/licenses/catch2.txt](third_party/licenses/catch2.txt)

## OpenSSL

- Version/ref: 3+ (system resolved)
- Delivery / scope: system / runtime
- License evidence: Version-specific system package terms; OpenSSL 3 generally Apache-2.0
- Upstream: [OpenSSL](https://www.openssl.org/)

find_package(OpenSSL 3 REQUIRED COMPONENTS Crypto); record exact resolved version and notices per release

## VitePress

- Version/ref: 1.6.4
- Delivery / scope: npm / documentation
- License evidence: MIT
- Upstream: [VitePress](https://github.com/vuejs/vitepress)
- Exact upstream license text: [third_party/licenses/vitepress.txt](third_party/licenses/vitepress.txt)

Transitive versions in lockfile; installed-package license bundle generated during site build

## Lucide icons

- Version/ref: 0.468.0
- Delivery / scope: two vendored SVGs for documentation navigation
- License: ISC; preserve the upstream Feather (MIT) attribution too
- Upstream: [Lucide](https://github.com/lucide-icons/lucide/tree/0.468.0)
- Exact license text: [third_party/licenses/lucide.txt](third_party/licenses/lucide.txt)

The published documentation attribution bundle includes this license. No CDN is used.

## Unconfigured Wasmtime reference

The incomplete WASM source includes `wasmtime.h`, but no configured Wasmtime
version or integrated SDK is present. Version-specific provenance and licensing
remain unresolved; this is a source reference rather than a declared shipped dependency.
See the [dependency register](third_party/dependencies.json) and
[history reconstruction](docs/project/timeline.md).

## YAML parser

The documentation maintenance tool uses yaml 2.8.2 under ISC. Its exact installed-package license is preserved in [third_party/licenses/yaml.txt](third_party/licenses/yaml.txt), and the npm lockfile records the package integrity.

## Markdown library tools

The documentation build renders repository Markdown with markdown-it 15.0.3 and sanitizes imported HTML with sanitize-html 2.18.2. Both use MIT licenses, preserved in [markdown-it.txt](third_party/licenses/markdown-it.txt) and [sanitize-html.txt](third_party/licenses/sanitize-html.txt). These are build tools; the published site needs no server or external search service.
