# API guide

SMO is currently a Linux CLI project with experimental C++ extension surfaces.
This is a source navigation guide, not a promise of a stable external SDK or HTTP API.

## Interface maturity

| Surface | Source | State |
| --- | --- | --- |
| Runtime execution | `core/runtime/runtime_kernel.hpp` and `.cpp` | Implementation present; internal integration API |
| Native contracts | `core/runtime/contract_interface.hpp` | Abstract interface and `NativeContract` base present |
| Execution types/services | `core/runtime/runtime_types.hpp`, `runtime_context.hpp` | Shared internal types; read alongside runtime source |
| Client | `sdk/client/client.h` | Declaration-only surface; standalone include also fails in the scoped audit |
| Plugin | `sdk/plugin/plugin.h` | Abstract extension interface; packaging/loading contract not established |
| Build consumers | `sdk/CMakeLists.txt`, root `CMakeLists.txt` | In-tree interface targets/aliases; not a validated external package recipe |
| CLI commands | `cmd/` | Existing user-facing entry points; consult implementation and current CI |

## Runtime execution

The audited `smo::runtime::RuntimeKernel` declares:

```cpp
Result<RuntimeResult> execute(const RuntimeRequest& req);
Result<std::string> execute_async(const RuntimeRequest& req);
Result<RuntimeResult> get_async_result(const std::string& execution_id);
Result<void> cancel_async(const std::string& execution_id);
Result<AsyncExecution::State> get_async_state(const std::string& execution_id);
```

Its constructor receives `EventBus`, `OutputManager`, `Dispatcher` and
`PlanResolver` references. Creating those services and their dependencies is part
of runtime composition; these signatures alone are not a standalone client example.

Inspect [the header](https://github.com/D-O-T-Solutions/smoframework/blob/main/core/runtime/runtime_kernel.hpp)
and [implementation](https://github.com/D-O-T-Solutions/smoframework/blob/main/core/runtime/runtime_kernel.cpp)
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

## Plugin interface

`smo::Plugin` declares `name()`, `opcode()` and `execute(const PluginContext&)`.
`PluginContext` carries contract/requester strings, parameters JSON and granted
capabilities. Before publishing a plugin SDK, establish loading, ownership,
ABI/version compatibility, error translation and test coverage.

## What comes next

The latest WASM `.cpp` files are not wired into CMake and their required headers
are missing from the repository. See the [history reconstruction](../project/timeline.md)
before treating that work as an available SDK.

Select supported interfaces, add compiled examples, verify package exports and
generate reference documentation from that boundary. This is phase 4 of the
[roadmap](../project/roadmap.md); the [status report](../project/status.md) remains
the source for observed implementation maturity.
