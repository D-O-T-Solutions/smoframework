# runtime/

This directory contains the active worker-pool implementation plus historical
interface placeholders. Canonical execution composition is owned by
[`core/runtime/engine`](../core/runtime/engine/CMakeLists.txt) and
[`RuntimeKernelService`](../core/runtime/runtime_kernel_service.hpp), not a
second top-level `smo::Runtime` facade.

## Active ownership

`workerpool/workerpool.cpp` and `.hpp` are used by the canonical runtime engine.
The engine compiles the implementation once. The old worker-pool CMake file is
not added by this directory; it is not a second build owner.

The active scheduler, FSM, persistence and runtime implementations are under `core/`.
Their actual behavior and remaining gaps are tracked in the current audit; an
implementation path is not a completeness claim.
For example, the execution scheduler is
[`core/runtime/scheduler.hpp`](../core/runtime/scheduler.hpp). A source include
such as `<runtime/scheduler.hpp>` may resolve through the `core` include root;
it does not refer to the placeholder `runtime/scheduler/` directory below.

## Deferred interfaces

The `scheduler/`, `fsm/`, `audit/` and `recovery/` CMake targets remain interface
placeholders without a consumer-backed implementation here. They are not proof
of scheduling, isolation, audit or recovery behavior. Their separate disposition
remains part of the [wiring investigation](../docs/project/core-wiring-investigation.md).

## Retired pre-alpha facades

On 2026-12-03, the two incompatible `runtime.h`/`runtime.hpp` contracts and unbuilt
`runtime.cpp` facade were retired with their otherwise unconsumed executor and
sandbox implementations. The executor/sandbox objects had been appended to
`smo_runtime`, but no genuine repository caller remained outside that unbuilt
facade. The [source-backed audit](../docs/project/core-wiring-investigation.md)
tracks the decision and required regression evidence.

This removes APIs/symbols from the pre-alpha source tree and runtime archive;
external consumers must rebuild and migrate to the canonical engine. Repository
caller searches do not establish that unknown external source/archive consumers
are absent. The original implementation remains in Git history; no replacement
sandbox, stable binary ABI or completion of all RFC 0025 goals is claimed.
