# Architecture map

SMO currently exposes its behavior through Linux CLI applications. The C++ tree
also contains runtime and mesh subsystems at varying maturity. This map identifies
where to investigate; it does not certify end-to-end completion.

The [first consistency audit](../project/audit-2026-11-29.md#observed-composition)
adds an observed build/composition diagram and records responsibility, lifecycle
and interface gaps at a pinned snapshot. [ADR 0002](../decisions/0002-consistency-safety-and-verification.md)
sets the work priority: characterize behavior and ownership before further refactors.

```text
Linux CLI entry points                       cmd/
          |
          v
Intent parsing / compilation                 cmd/smo-cli/, compiler/
          |
          v
Runtime kernel / plans / contracts           core/runtime/, contract/, runtime/
          |
          +--- policy, capabilities, identity core/acl/, core/capability/, core/identity/
          +--- packet/session/network        protocol/, core/session/, core/network/
          +--- transport                     core/transport/, transport/
          +--- persistence                   core/storage/, storage/
          +--- cryptographic providers       core/crypto/, providers/, third_party/
```

## Read the code in this order

1. `cmd/smo/main.cpp` and `cmd/smo-node/main.cpp` show application composition.
2. `core/runtime/runtime_kernel.hpp` exposes synchronous/asynchronous request execution.
3. `core/runtime/contract_interface.hpp` describes contract metadata, lifecycle and execution.
4. `core/runtime/runtime_context.hpp` and `runtime_types.hpp` carry services, values and results.
5. `core/runtime/runtime_bridge.hpp` links runtime handling to the packet path.
6. `core/transport/` and `core/network/` show the existing POSIX and mesh boundaries.

## Boundaries that need clarification

`core/runtime/` and `runtime/` are both in the build. Likewise, `core/transport/`
and `transport/`, and `core/storage/` and `storage/`, are distinct trees. Do not
merge or rename them based only on their names. Follow the CMake dependency graph
and call sites before proposing a public-library boundary.

`sdk/` contains experimental interfaces; installed headers and `smo::` CMake aliases
do not by themselves establish a versioned external SDK. See the [API guide](../api/index.md).

## Platform boundary

The active runtime uses Linux/POSIX facilities directly: sockets and polling,
process control, filesystem permissions and entropy. Some third-party wrappers
contain Windows branches, but that does not make the runtime a Windows port.
The [roadmap](../project/roadmap.md) extracts these seams before adding native
Windows CI and interoperability gates.

## Design history

The [specification index](../design/specification.md) and [RFC register](../design/rfcs.md) preserve design intent.
Historical architecture reports are in the [archive](../history/index.md).
Use [project status](../project/status.md) for implementation evidence and known gaps.
