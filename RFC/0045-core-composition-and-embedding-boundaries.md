# RFC 0045 — Core composition and embedding boundaries

- Status: Review
- Authors: DiOfTeSo maintainers
- Created: 2026-12-03
- Updated: 2026-12-03
- Extends: RFC 0002, 0035, 0036, 0037, 0039
- Related proposals: RFC 0041, 0042, 0043, 0044
- Supersedes: None
- Implementation: Compatible execution-ownership correction in progress; remaining boundaries proposed

## Problem and goals

The maintainer requests a deep core refactor that makes the layered runtime
design usable as a product. Feature growth is secondary. The result must support
a reproducible MVP, clear library entry points for desktop/web adapters and
native extensions, and explicit observation APIs.

At `6a71811`, NodeRuntime constructs two kernel/bridge pairs. Contract registration
uses one pair while service lifecycle calls address another. Several top-level
`runtime/` directories append source into a target declared under `core/runtime/`.
Unimplemented SDK declarations, runtime services, transport admission and telemetry
are not a single supported external interface.

This proposal separates ownership and contracts rather than creating a container
that exposes every subsystem. Historical RFC status and implementation status
remain independent; this document does not retroactively accept draft RFCs.

## Layer and ownership rules

| Boundary | Responsibility | Permitted dependencies |
| --- | --- | --- |
| Application adapters | CLI, future desktop host, web gateway; present request/result | Application execution API and observation API |
| Application composition | Register contracts/plans and bind existing admission/services | Runtime execution, explicit domain services, adapters |
| Runtime execution | Resolve/execute requests through the existing kernel, dispatch contracts, return typed results/actions | Runtime types, contract/service interfaces, supplied output/events |
| Domain capabilities | Identity, authority-issued grants, session scope and required capability declarations | Their existing domain contracts; no UI/plugin-created grant |
| I/O adapters | Listener/session I/O, persistence and exporter protocols | Narrow domain/runtime ports; resource ownership belongs here |
| Observation | Metrics, health values, execution/audit observation and trace collection/export | Read models and explicitly subscribed events; no command authority |

Service availability, contract-required capabilities and authority/session-granted
capabilities are different concepts. A plugin declaration or caller JSON is not
a capability grant. Existing admission/policy semantics are preserved by the
first refactor; their complete conformance is not established by ownership tests.

`Dispatcher::execute` and `RuntimeBridge` are internal adapters, not alternate
public application submission endpoints. Existing functional domain-event
callbacks are not silently removed or reclassified as harmless observation.

## First compatible implementation slice

`RuntimeKernelService` becomes the daemon's canonical execution owner:

```text
NodeRuntime
  owns EventBus + OutputManager
  owns RuntimeKernelService
    owns Dispatcher + PlanResolver + RuntimeKernel + RuntimeBridge
  owns ContractRegistryService
    borrows the canonical dispatcher + bridge
```

The owned constructor takes `EventBus&` and `OutputManager&`; their owner must
outlive the service. The existing four-dependency constructor remains available
for borrowed composition and custom plan providers. This preserves source
compatibility while removing the daemon's duplicate execution graph.

This preserves the existing constructor at source level, not binary ABI. The
pre-alpha library has no stable C++ binary ABI; consumers must rebuild. In
particular, normalizing ErrorCode's mixed-width bitfields changes enum storage
to 32 bits and fixes its Windows size from five to four bytes. Typed values and
the 10-bit code mask remain unchanged; object bytes are not a wire format.

The service owns execution composition only. It does not acquire sockets, own
authority/session managers, become a service locator or implement policy anew.
Kernel algorithms, async behavior, packet formats and admission are unchanged.

## Application, extension and observation API direction

| Surface | Current disposition | Acceptance before an external support claim |
| --- | --- | --- |
| Synchronous embedded execution | Existing kernel/service composition; experimental in-process API | Compiled consumer, real request/result and failure-path checks |
| Native C++ contracts | Existing `ContractInterface` / `NativeContract` | Explicit transferred ownership, metadata and host lifecycle |
| Desktop/web commands | Future adapters over application execution | Same canonical path; separately specified transport/admission contract |
| Remote SmoClient | Declaration-only today | Implemented, linked and executed client/server example |
| Binary plugins | Abstract interface/ABI metadata are insufficient | Loader, calling convention/version, ownership/error and compatibility tests |
| Metrics | Local collector and Prometheus representation exist | Typed/read-only consumption and exporter tests |
| Health | Named checks exist; old HTTP JSON declaration has plaintext body | Typed snapshot, valid JSON and explicit healthy/unhealthy HTTP behavior |
| Traces | Local spans and exporter exist separately | Explicit collector/exporter wiring and end-to-end export test |
| Events/audit | Existing EventBus and stores have different roles | Subscription lifetime, delivery/persistence semantics and actual event coverage |

Installed headers or an INTERFACE CMake target do not establish a supported SDK.
The first compiled consumer is an in-tree library example. Installed-package
consumption requires a separate compile/link/run check before documenting a
`find_package` recipe. Browser-native/WASM support is a separate platform target.

## Resource lifecycle direction

Listener ownership belongs to a small network resource type with borrowed
accessors, explicit close and safe destruction. UDP optionality and mandatory TCP
startup remain composition decisions. Rebinding must not silently discard a live
listener. Cleanup must attempt all acquired handles, including after partial
startup, and repeated cleanup must be safe.

The existing low-level TCP implementation gains one socket platform seam rather
than a parallel Windows protocol. SocketHandle stays `int` on Linux and keeps
pointer width on Windows. Borrow/transfer APIs must distinguish handle ownership
from protocol-open state. Existing Linux descriptor callers remain source
compatible; SecureSession/domain consumers require explicit later migration.
Keep the existing host-order frame bytes unchanged while checking native
little-endian Linux/Windows interoperability. This is not a protocol endian
redesign or a new authenticated submission API.

Daemon rollback and shutdown ordering need explicit tests with recording
collaborators and actual resource checks. New rollback guarantees are intentional
behavior changes, not claims that the old code already provided them.

## Migration and validation

1. Give the daemon one execution owner and characterize the actual synchronous
   kernel/bridge/contract path, including errors and borrowed-constructor compatibility.
2. Isolate listener ownership and partial-start cleanup while preserving protocol
   callbacks and making lifecycle transitions explicit.
3. Introduce a compiled library consumer and a precise API maturity table;
   separate execution, native registration and observation.
4. Repair observation adapters against executable contracts. Do not advertise
   local span collection as verified remote OTLP delivery.
5. Verify a reproducible MVP scenario through real entry points with request,
   result, audit/metrics and explicit limits. A local embedding example alone
   does not establish a two-node mesh or complete capability enforcement.

The maintainer requires native Linux ↔ Windows for this MVP. WSL is excluded.
Portable engine/component tests come first, followed by the existing transport's
OS boundary and a real cross-machine path. Linux-only completion, loopback tests
and exchanging fixture files cannot satisfy that acceptance criterion.

Every slice must build the affected consumers, retain existing checks, register
new behavior tests in the CTest scope manifest and pin CI source/results. Do not
weaken benchmark thresholds, remove meaningful negative checks or declare every
historical capability implemented. Compatibility aliases/adapters must have a
named consumer or migration purpose.

## Decision record

The maintainer explicitly directed the core-first refactor and inclusion of
library/extension APIs and telemetry on 2026-12-03. This accepts the work's
priority and intended boundaries, not every external API in this proposal.
The first compatible ownership correction implements RFC 0035's existing single
pipeline direction. Remaining API, lifecycle and packaging decisions stay under
review and need their own implementation evidence.

## Evidence and remaining gaps

Initial source: `6a71811`. Ownership source: `core/runtime/node_runtime.cpp`,
`runtime_kernel_service.hpp/.cpp`; characterization:
`tests/unit/core/runtime/test_runtime_kernel_service.cpp`.
CI evidence is recorded in [the active core workstream](../docs/project/roadmap.md#core-refactor-workstream).
ARC-01/02/03/04, API-01 and the wider RFC/integration gaps remain independently
tracked in [the gap register](../docs/project/quality-audit.md).
