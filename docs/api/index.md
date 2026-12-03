# API guide

SMO's full daemon is currently Linux-only. Its extracted C++ execution engine
can also build natively on Windows. The library boundary below is experimental;
it has no stable C++ binary ABI. Rebuild consumers against the same revision.
Desktop hosts, web gateways and plugins must keep transport admission and
capability grants outside caller-controlled request data.

## Interface maturity

Cryptographic function tables are not yet a complete replacement/unload API.
See the [source-backed crypto-agility assessment](../project/crypto-agility.md)
for the compiled-provider, wire, key-lifetime and migration boundaries.

| Surface | Source | State |
| --- | --- | --- |
| Embedded execution | `core/runtime/runtime_kernel_service.hpp`, `core/runtime/engine/` | Experimental owned/borrowed composition and installed-package consumer; six native Linux/MSVC configurations pass at `e423e03` |
| Native contracts | `core/runtime/contract_interface.hpp` | Abstract interface and `NativeContract` base present |
| Execution types/services | `core/runtime/runtime_types.hpp`, `runtime_context.hpp` | Shared internal types; read alongside runtime source |
| Client | `sdk/client/client.h` | Declaration-only surface; standalone include also fails in the scoped audit |
| Plugin | `sdk/plugin/plugin.h` | Abstract extension interface; packaging/loading contract not established |
| Build consumers | `examples/runtime_embedding.cpp`, `tests/integration/runtime_package_consumer/` | Real engine example and installed-package consumer; separate from declaration-only client SDK |
| Metrics/health | `core/runtime/telemetry.hpp` | Local Prometheus text, typed health snapshot and JSON rendering; HTTP adapter uses 200/503 |
| Traces | `core/runtime/span.hpp`, telemetry and OTLP exporter | Collector/exporter present separately; remote delivery not verified |
| Low-level TCP | `core/transport/portable/`, `socket_platform.*` | Existing protocol port with native socket/wire tests; plain TCP, separate from SecureSession and remote client SDK |
| CLI commands | `cmd/` | Existing user-facing entry points; consult implementation and current CI |

## Build and try the embedded engine

The standalone build uses the same production source files as the daemon, without
fetching mesh/crypto/storage dependencies. Use an existing C++20 compiler, CMake
3.20+, and Python 3.8+ for the acceptance tests. On this Windows workstation:

```powershell
cmake -S core/runtime/engine -B D:/LIB/smoframework/engine-dev -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DCMAKE_INSTALL_PREFIX=D:/LIB/smoframework/engine-installed
cmake --build D:/LIB/smoframework/engine-dev
ctest --test-dir D:/LIB/smoframework/engine-dev --output-on-failure
D:/LIB/smoframework/engine-dev/smo-runtime-embedding.exe --message "hello from SMO"
```

Run these commands from the repository root. The example registers one native
echo contract, executes it through the actual kernel, and emits JSON containing
the output, execution ID, contract-call count, metrics and health. Unknown
contracts return an error and a nonzero exit code. This is local embedding;
it does not establish a network session or a capability enforcement boundary.

The package provides `smo::foundation`, `smo::telemetry`, `smo::runtime_engine`
and `smo::listener_bindings`. It installs a curated header closure, rather than
treating every historical SDK header as a supported API. To exercise the supplied
external consumer using only installed include/library paths:

```powershell
cmake --install D:/LIB/smoframework/engine-dev
cmake -S tests/integration/runtime_package_consumer -B D:/LIB/smoframework/engine-consumer -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_PREFIX_PATH=D:/LIB/smoframework/engine-installed
cmake --build D:/LIB/smoframework/engine-consumer
ctest --test-dir D:/LIB/smoframework/engine-consumer --output-on-failure
```

The consumer uses `find_package(SmoRuntimeEngine CONFIG REQUIRED)` and links
`smo::runtime_engine` plus `smo::listener_bindings`. Linux uses the same source
directory and targets with native GCC/Clang and suitable build/install paths.
MSVC uses its native generator and `--config Debug` (or Release) on build,
test and install commands. See [verification evidence](../project/ci-status.md#core-composition-and-portable-package).

## Runtime execution

Declare caller-owned `EventBus` and `OutputManager` before
`RuntimeKernelService service(bus, output)`. The service owns one dispatcher,
plan resolver, kernel and bridge. Register transferred `unique_ptr` contracts
through `service.dispatcher()` and execute through `service.kernel()`. The event
bus and output manager must outlive the service. The four-reference
`Dependencies` constructor remains available for a borrowed dispatcher and
custom plan resolver; all supplied objects must outlive the service.

Current `initialize`, `tick` and `shutdown` hooks are no-ops. They do not manage
networking, grant capabilities or provide a documented async drain/cancellation
contract. The characterization example exercises synchronous execution only.

The audited `smo::runtime::RuntimeKernel` declares:

```cpp
Result<RuntimeResult> execute(const RuntimeRequest& req);
Result<std::string> execute_async(const RuntimeRequest& req);
Result<RuntimeResult> get_async_result(const std::string& execution_id);
Result<void> cancel_async(const std::string& execution_id);
Result<AsyncExecution::State> get_async_state(const std::string& execution_id);
```

The lower-level kernel constructor still receives `EventBus`, `OutputManager`,
`Dispatcher` and `PlanResolver` references. Prefer the composition owner above
when building an embedded host. Async signatures remain experimental; the new
synchronous example does not validate concurrent shutdown or async isolation.

Inspect [the header](https://github.com/diofteso/smoframework/blob/main/core/runtime/runtime_kernel.hpp)
and [implementation](https://github.com/diofteso/smoframework/blob/main/core/runtime/runtime_kernel.cpp)
together. The status audit records current validation limits.

## Contract authoring

`smo::runtime::ContractInterface` requires `id()`, `metadata()`,
`required_capabilities()` and:

```cpp
Result<ContractResult> execute(
    const ContractInput& input,
    const RuntimeContext& ctx) override;
```

Optional lifecycle hooks are `initialize`, `shutdown` and `validate`.
`NativeContract` implements the identity/metadata accessors. Read
`core/runtime/contract_interface.hpp` and the implementations in
`core/runtime/contracts/` for the actual service and capability rules. Interface
presence does not demonstrate sandboxing, authorization or security completeness.

## Client SDK gap

`smo::SmoClient` declares a constructor taking `std::unique_ptr<Transport>`,
`connect(const Endpoint&)` and `submit(const Intent&)`. No corresponding
`SmoClient::` implementation was found in the active source. Do not distribute a
“working client” quickstart until implementations, linkage and CI examples exist.

The [first consistency audit](../project/audit-2026-11-29.md) also reproduced a
standalone include failure caused by unresolved transport type names. Track the
surface as API-01 in the [gap register](../project/quality-audit.md). Supporting
the CLI alpha does not establish a usable external client SDK.

## Observation API

`Telemetry::metrics_snapshot()` returns Prometheus text. Counter, gauge and
histogram registration/updates remain explicit host responsibilities.
`health_snapshot()` returns `HealthSnapshot { healthy, checks }` with named
boolean results; `to_json()` serializes it. Each registered callback runs once
per snapshot in registration order; exceptions mark that check unhealthy without
including callback diagnostics in the JSON. With no checks, health is healthy.
The HTTP `/health` adapter returns this JSON and 200 or 503. Legacy
`health_status()` text remains available to existing callers.

`get_completed_spans()` drains collected spans; it is not a passive read or a
verified remote-export API. `export_spans_to_otlp()` is currently a no-op and
the separate exporter is not proven wired through production. EventBus callbacks
and persistent audit stores have distinct delivery/ownership semantics; this
slice does not establish a durable subscription API or complete audit coverage.

## Native socket boundary

`smo::tcp_transport` is a separate build target over the existing low-level TCP
implementation. `SocketHandle` is `int` on Linux and pointer-width on Windows;
`native_handle()` borrows it and `release_native_handle()` transfers ownership,
invalidating the original session's handle. Existing `fd()` / `release_fd()`
aliases retain Linux source compatibility. Never narrow Windows handles into an
`int`. The shared seam handles Winsock startup and socket I/O/error translation.

The existing 11-byte packed frame and version exchange remain unchanged. Header
integers currently follow host order; tests pin Linux/Windows little-endian-x64
interoperability, not a newly portable network-byte-order format. SecureSession
and its descriptor consumers still need migration before the complete authenticated
path can run on Windows. The test fixture is a bounded wire probe, not an
application endpoint or a remote authorization API.

## Plugin interface

`smo::Plugin` declares `name()`, `opcode()` and `execute(const PluginContext&)`.
`PluginContext` carries contract/requester strings, parameters JSON and granted
capabilities. Before publishing a plugin SDK, establish loading, ownership,
ABI/version compatibility, error translation and test coverage.

## What comes next

The latest WASM `.cpp` files are not wired into CMake and their required headers
are missing from the repository. See the [history reconstruction](../project/timeline.md)
before treating that work as an available SDK.

Continue from the experimental compiled boundary toward a native Linux/Windows
MVP, then specify remote-client and plugin contracts with real consumers. Follow
the [core workstream](../project/roadmap.md#core-refactor-workstream); the [status report](../project/status.md) remains
the source for observed implementation maturity.
