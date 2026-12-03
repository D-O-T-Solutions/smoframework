# Core wiring investigation

Three parallel public-source reviews, **2026-12-03**, pinned to
[`d4fd81b792e7ae4eafbdd9506701d8bc8a5c43c6`](https://github.com/diofteso/smoframework/commit/d4fd81b792e7ae4eafbdd9506701d8bc8a5c43c6).
This is evidence for the core-first [workstream](./roadmap.md#core-refactor-workstream),
not a declaration that every function, platform or security boundary was audited.
The [gap register](./quality-audit.md) remains the single repair tracker.

## Coverage and observed product path

The reviewers inspected CMake target links/source ownership, production/test
consumers, synchronous execution and action flow, selected service/subscription
lifetimes, telemetry adapters, SDK surfaces and remaining platform imports.
Private security triage, authentication/policy analysis and async/concurrency
verification were outside these assignments.

```text
smo-node CLI -> NodeRuntime
  -> RuntimeKernelService (one execution owner)
  -> ContractRegistryService -> RuntimeBridge -> RuntimeKernel
  -> resolved plan -> contract -> result/actions
  -> response adapter -> ActionExecutor
```

The embedded example ends at kernel/result rather than exercising the complete
daemon response/action path. The recent canonical execution owner and portable
engine/TCP targets are real build/ownership corrections. They do not remove the
remaining connections below.

## Confirmed structure and behavior

| Gap | Evidence at the pinned source | What must be verified before closure |
| --- | --- | --- |
| ARC-01: dependency cycles | `core/CMakeLists.txt` ↔ `providers/blake3_provider/CMakeLists.txt`; `core/runtime/CMakeLists.txt` ↔ `core/observability/CMakeLists.txt` | Move actual shared implementation ownership into narrow dependencies; independently link hashing/observation without the daemon/domain archives and verify an acyclic target graph |
| ARC-02: composition remains mixed | NodeRuntime's TU contains daemon ownership, loop callbacks, mesh-state interpretation and public CLI commands; command callers pull the same archive object | Separate existing command/loop responsibilities with named consumers and real startup/rollback/dispatch tests; avoid another universal coordinator |
| ARC-03: conflicting inactive facades | Both `runtime/runtime.h` and `.hpp` define incompatible `smo::Runtime`; concrete `.cpp` is unbuilt. Executor/sandbox objects still append to active `smo_runtime`; no genuine external consumers found | Explicit pre-alpha retirement, no remaining consumers/build references, full runtime/consumer checks; retain the active worker pool |
| RFC-03: action ownership | PlanExecutor processes returned NextActions, kernel preserves them, response adapter invokes ActionExecutor on them again | Source flow confirmed; reproduce each intended effect through the full adapter path and establish exactly one consumer before changing behavior |
| EXE-01: output is overstated | One actual synchronous echo invocation stores a real result plus `local/test/test/success`; both count as successes | One completed execution yields one correctly correlated record and truthful summary, including repeated calls |
| EXE-02: plan snapshot is not retained | Kernel resolve/validate and execute_plan each call PlanResolver; PlanProvider is a callable, not a declared immutable value | Resolve once and execute that validated plan identity; verify provider invocation count and behavior before altering the pipeline |
| EXE-03: scheduling is disconnected | submit stores in `tasks_`; scheduling consumes `pending_queue_`, which is never populated. Public result returns a fabricated string | Honest queue/admission/result states plus a separate demonstrated runner path. Enqueue alone does not establish execution/retry support |
| OBS-01: observation differs from execution | Kernel calls contracts directly rather than the dispatcher path containing metrics. Five daemon health checks return true; membership epoch is clock modulo a constant | Real invocation has one correlated observation; health/epoch read actual component/domain state rather than placeholders |
| OBS-02: tracing has no production bridge | Collector drain and exporter enqueue have no production caller joining them; exporter startup is not span production or delivery | One explicit lifecycle owner, actual execution span, receiving local collector and defined shutdown behavior |
| LIF-01: subscription/global graph ownership | EventRegistryService drops subscription IDs and registers copies of live services globally; no registry readers found. It is declared before the borrowed EventBus | Establish owner/teardown and declaration order together; no duplicate callbacks after lifecycle cycles. Withdraw unused clone registry wiring unless a genuine consumer requires it |
| API-01: unsupported historical SDK | Client header fails standalone inclusion and has no implementation; plugin targets are interface-only while umbrella installation includes them | Retire/defer unsupported surfaces explicitly or provide actual installed consumers/product paths. Preserve the working experimental engine package distinction |

These findings do not imply that every module is defective. A successful static
archive build can contain dependency cycles, disconnected modules and placeholder
observations. Line count alone was not used as a god-object diagnosis.

## Native reproductions

**Output:** a fresh native Windows CMake harness links the actual canonical
engine and executes one fixed echo contract once. Returned status/output/ID are
correct, but OutputManager reports total=2 and success=2, including a second
`local/test/test` row. The discrepancy probe intentionally exits 3. The ordinary
correlated row originates in `aggregate()`, not an extra execute_plan record.
This distinguishes a confirmed result-count defect from a broad execution failure.

After the synthetic row is withdrawn, a second native probe returns a completed
business-failure value from the actual contract. RuntimeResult reports Error but
the remaining row still reports success. The next observation-only correction
maps that row to the already returned outcome; its regression fails before and
passes after. Ordinary Result errors still return the existing `plan compensated`
error with no stored row; that early-return path is unchanged.

**Actions:** a frozen native snapshot combines the actual kernel, plan executor,
EventBus and ActionExecutor with their real implementation dependencies. One
EmitEvent step produces one publication in the kernel and a second when its
returned action reaches ActionExecutor. Two EmitEvent steps produce two kernel
publications but return only the last action, which publishes again. Two Notify
steps return only the last notification, losing the first. These discrepancy
probes intentionally exit 2. The snapshot manifest records the base commit plus
the working-tree kernel overlay; it is not represented as an immutable HEAD-only
build or a full network/admission-handler test.

Action ownership cannot be corrected by dropping the outer handler wholesale:
production echo relies on its DispatchMessage response, while outer EmitEvent
also has configured store/audit behavior absent from the inner publication.
The repair needs explicit per-step action outcomes/lineage, retention across all
steps, one intended effect invocation and preserved observation/persistence.
This is an acceptance direction, not an implemented or accepted new action API.

**Scheduler:** a native probe links real `scheduler.cpp` and `error.cpp`, registers
a healthy capacity node and submits one eligible targeted task. It observes
pending status, zero pending/running/completed counters, unchanged capacity and
`result_for_probe-task` despite no execution. It intentionally exits 2. There is
no public assignment accessor; source inspection establishes the missing queue
insertion. No worker execution or distributed retry was demonstrated.

Both reproductions use public APIs/real implementations without mocks, sleeps,
concurrency or security probes. Exact commands, sources, hashes and results are
retained in maintainer-local evidence. New regression checks must preserve these
behavioral assertions rather than bless the placeholder outputs.

### First repair in progress

EXE-01's first change removes only the hardcoded synthetic success row from
synchronous execute. A new real-engine regression checks single/repeated calls,
actual contract/returned execution IDs and totals 1 → 2. It fails against the old
kernel and passes after the correction. Local native Debug/Release engine and
installed-consumer checks pass; fresh CI is pending. The original probe changes
from two records to one without changing contract invocation/output.
Broader outcome/status, per-node aggregation and observation contracts remain
separate work; this result is not a full output-system closure.

The completed business-failure correction now passes the real native probe and
Debug/Release engine/installed-consumer checks (eight composition cases within
the same CTest entry). It preserves output data and actual IDs while matching the
existing RuntimeResult success/error classification. Fresh CI remains required;
broader status classification and early-error aggregation are unchanged.

The first ARC-01 correction removes observability's links to both monolithic
archives and links its actual telemetry/foundation dependency. A standalone
harness configures with no `smo_core` or `smo_runtime` target; its actual five
production translation units plus consumer compile/link/run on native Kali.
This verifies component independence, response serialization and stopped adapter
lifecycle, not network delivery. Fresh standalone Linux/full-root CI is pending.
The separate core/BLAKE3-provider cycle remains open.

ARC-03's minimal retirement removes the two incompatible unused Runtime facades
and their otherwise unconsumed executor/sandbox implementations (11 files).
Their archive additions/legacy target are withdrawn; active worker-pool files
are unchanged. Remaining interface placeholders are explicitly deferred in
`runtime/README.md`. Native Debug/Release engine and installed consumers pass
against an isolated hash-pinned snapshot, but full Linux/package validation is
still required. This pre-alpha source/archive-symbol retirement requires
rebuilding/migrating external consumers; no stable binary compatibility is claimed.

## Repair order and integration rule

First correct truthful result/observation boundaries with focused reproductions.
Then remove build cycles and unused parallel graphs; characterize action ownership
through the real response adapter before moving responsibilities. Preserve named
consumers, wire bytes and actual working paths during each extraction.

The [amended RFC 0024](../../RFC/0024-crypto-suite-freeze.md) restores algorithm
agility as a design invariant; [AGL-01](./crypto-agility.md) identifies where crypto
is still concretely wired. This is part of the same reconstruction, alongside
native Linux/Windows execution, a real library API and truthful telemetry.
No feature is complete merely because a class, registry entry or green test exists.
