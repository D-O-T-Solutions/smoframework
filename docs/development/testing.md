# Test scopes and evidence

This guide resolves the reporting defect recorded as
[TST-02](../project/quality-audit.md). CTest entries are executable registrations;
one entry may contain many checks, and a passing entry does not establish complete
feature coverage.

## Run a configured Linux runtime build

From the repository root, after configuring and building with CMake:

```sh
python3 scripts/run-ctest.py --build-dir out/linux-release
```

Python 3.8+ and CMake/CTest 3.20+ are required. Use `--config Release` for a
multi-configuration generator. The runner inherits sanitizer settings and
`CTEST_PARALLEL_LEVEL` from the environment.

The runner reads CTest's actual JSON inventory before executing anything. Every
entry must have exactly one ownership label: `smo` or `upstream`. Unlabeled or
ambiguously labeled entries, missing required SMO names, duplicate names, an empty
runtime dependency scope, and retired placeholder names fail validation.

Both nonempty scopes run separately, including when the first scope fails. A
failure in either scope fails the command and the required CI status. Dependency
self-tests remain enabled. They are not counted as SMO behavior checks.

Each invocation replaces its previous reports under `BUILD_DIR/ctest-reports/`:

| File | Evidence |
| --- | --- |
| `inventory.json` | Raw CTest inventory, including labels and commands |
| `summary.json` | Validity, profile, names/counts per scope and execution status |
| `smo.log`, `upstream.log` | Separate CTest output for each scope |
| `smo.xml`, `upstream.xml` | JUnit reports when CTest supports `--output-junit` (3.21+) |

CTest 3.20 still runs both scopes and writes logs/JSON; the summary explicitly
records unavailable JUnit support. Invalid inventory stops execution, writes a
rejection summary and removes stale reports. CI uploads reports even after test
failure; a configure/build failure may occur before reports exist.

## What changed and what remains unverified

The old `core`, `protocol` and `compiler` entries only returned zero. Their three
source files and registrations have been withdrawn. Existing behavior suites such
as `protocol_model`, `identity_model` and `error_model` remain registered. This
removal adds no compiler verification: compiler behavior remains unverified.

The runtime profile in `tests/ctest-scopes.json` requires 45 SMO
entries: 40 central/integration registrations, three federation registrations and two platform
helper registrations. Additional correctly scoped entries are allowed. The
`BUILD_BENCHMARKS=ON` configuration also labels its five additional project entries
as `smo`; those entries do not validate the separate performance regression gate.
The exact dependency count comes from each build's inventory; it is not hardcoded as a
coverage claim. See [pinned CI evidence](../project/ci-status.md) for executed
configurations and source commits.

When adding or changing a test, review its behavioral assertions and ownership.
Add genuinely required SMO entries to the manifest in the same change. Project
test directories carry the `smo` directory label; fetched dependency directories
carry `upstream`. Keep new registrations in the correct directory or explicitly
label them. Labels and a required-name list prevent reporting drift; they do not
measure assertion quality, RFC conformance or production readiness.

## Standalone Linux/Windows helper build

The platform profile requires only the two platform helper entries and explicitly
permits an empty dependency scope:

```powershell
python scripts/run-ctest.py --build-dir D:/LIB/smoframework/helper-build --profile platform
```

For MSVC builds add `--config Release`. Follow the
[platform helper guide](./platform-helpers.md) to configure/build and understand
which native clipboard/console checks require isolated CI environments. This
profile verifies that component boundary, not the full Windows runtime.

## Native core and TCP component builds

The [embedded API guide](../api/index.md#build-and-try-the-embedded-engine) shows
the standalone engine and installed-package consumer. The existing TCP
implementation can be built separately with an existing native C++20 compiler:

```powershell
cmake -S core/transport/portable -B D:/LIB/smoframework/tcp-dev -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug
cmake --build D:/LIB/smoframework/tcp-dev
ctest --test-dir D:/LIB/smoframework/tcp-dev --output-on-failure
```

The two CTest entries cover actual loopback transport/resource ownership and
six independent Python process/raw-socket wire checks. They retain a watchdog
and process timeouts. Linux uses native GCC/Clang and suitable output paths;
MSVC uses its native generator and configuration flags. No WSL is needed.

The fixture binary also supports a once-only `--server --host HOST --port PORT`
and `--client --host HOST --port PORT`, with optional `--fields`. By default the
server binds loopback and an ephemeral port, printing a flushed JSON readiness
line. Both roles exchange four fixed payloads and exit. An explicit LAN bind
allows a native cross-machine transport probe; use the reported port before the
30-second watchdog expires. This fixture contains no daemon, contract endpoint,
authentication or capability grants. Traffic alone is not the product MVP.

## Isolated Linux observation adapter

The Linux-only observability link boundary has a standalone harness at
`tests/integration/observability_component`. It links the actual HTTP/metrics/OTLP
adapter library to telemetry/foundation without either daemon/domain target.
Its component check opens no socket and does not establish HTTP/trace delivery
or a Windows HTTP port. Root Linux builds register it as
`observability_component_model`.

## Verify the reporting mechanism

```sh
python3 -B -m unittest discover -s scripts/tests -p test_run_ctest.py -v
```

These checks exercise rejected inventories, failure propagation in both scopes,
execution of dependencies after an SMO failure, older CTest capability handling,
and a real temporary CMake/CTest fixture. They test reporting infrastructure and
are reported separately from the SMO runtime entries. CI runs them on Linux and
Windows.
