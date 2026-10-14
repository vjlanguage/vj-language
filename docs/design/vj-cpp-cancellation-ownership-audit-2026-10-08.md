# C++ cancellation ownership: source audit and design boundary

Status: Current-source audit, selected design, and internal registry checkpoint. CancellationDomains is integrated with the scheduler session root and accepted external completion routing; public/source scoped cancellation remains unimplemented. T01 remains incomplete.

## Confirmed source state

| Boundary | Current behavior | Acceptance limit |
|---|---|---|
| `std.task.close` | Documents terminal-handle release; active tasks retain their scheduler owner | Not a cancellation trigger |
| `vj_cpp_task_scheduler_cancel` | Iterates all nonterminal scheduler tasks, marks them cancelled and clears the runnable queue | Scheduler-wide teardown; cannot isolate one request or child |
| `ScheduledTask` | Retains wait dependency, waiters and execution roots; no separate cancellation owner identity | Await dependencies do not define an ownership tree |
| HTTP abort | Marks response delivery aborted; retains handler/task roots until terminal observation | Socket detachment does not stop handler work |
| Standalone signals | Session catalogue installs `ProcessShutdown` only when HTTP service ownership exists; shutdown pump drains HTTP | Non-HTTP DB/FS automation does not use this graceful signal owner |
| Native completion services | Component cancellation cases exist for filesystem/database/bcrypt | C++ component tests do not prove source-language trigger or inflight product cleanup |

Sources: `engine/stdlib/std/task.vj`, `engine/cpp/src/typed_slot_interpreter.cpp`
(`ScheduledTask`, `CppTaskScheduler`, `vj_cpp_task_scheduler_cancel`),
`engine/cpp/include/vj/http_request_dispatch.hpp`,
`engine/cpp/include/vj/session_host_catalogue.hpp`, and
`engine/cpp/include/vj/process_shutdown.hpp`.

Do not expose scheduler-wide cancellation as a per-task operation. Do not infer
ownership from `waiting_on`: a task can be observed by multiple consumers, and
cancelling one observer must not invent authority over unrelated producers.
Cancellation notification, task settlement and native-work retirement are
separate transitions. Retain native operation inputs and completion routing until
accepted work retires, even when the original observer no longer receives a value.

## Mature mechanisms and fit

Go carries cancellation in an explicit context, propagates it to derived contexts,
and gives cancellation authority through a separate cancel function. Its package
guide also ties cleanup of associated timers/references to cancelling that owner.
[Go context](https://pkg.go.dev/context).

Node's AbortController notifies participating Promise APIs through an AbortSignal;
it carries a reason and does not claim to terminate arbitrary code or every
underlying synchronous operation. Its documentation recommends one-shot listeners
to avoid retaining cancellation observers.
[Node AbortController source documentation](https://github.com/nodejs/node/blob/main/doc/api/globals.md).

These mechanisms support an explicit cancellation owner and notification model,
with operation-specific cooperation. They do not justify killing native worker
threads, freeing borrowed request inputs immediately, or claiming SQLite interrupt
support from socket abort alone.

## Proposed ownership contract

1. A cancellation domain has a stable session-local identity and a parent. Each
   request invocation owns a distinct child; async descendants inherit that owner.
   Awaiting a task observes its result and does not transfer its producer owner.
2. Cancellation authority is explicit and separate from a passive observation
   handle. Compare a controller/token API against an owned task-scope API before
   choosing source syntax and authenticated host types.
3. Cancelling an owner is idempotent, records one cause, stops new descendant
   admission, and notifies only that owner and descendants. Unrelated sibling
   requests continue. Scheduler-wide cancel remains an explicit teardown action.
4. Cancellation becomes observable at defined cooperative execution boundaries.
   Decide behavior for runnable work, suspended awaits, native SQL/FS work, and
   CPU-only code separately. Do not promise immediate interruption of an accepted
   blocking operation without implementing and validating its cancellation path.
5. Accepted native work either supports safe interruption or drains before native
   resources and completion identities retire. Late completion cannot turn into
   a service-wide failure or settle a reused task slot. Rollback precedes lease
   reuse. Cancellation does not retroactively undo committed business work.
6. Scope retirement joins/drains owned work and releases listeners, timers, task
   roots, DB leases and file handles exactly once. Cancellation request alone is
   not proof that cleanup is finished.
7. Standalone process shutdown owns DB/FS/HTTP execution uniformly; embedding
   callers retain opt-in signal policy. Preserve signal-handler safety and do not
   use native thread termination to implement language task cancellation.

## Alternatives and implementation boundary

| Option | Cost and failure mode | Disposition |
|---|---|---|
| Wrap existing scheduler cancel as task cancel | Cancels siblings and listener root | Reject |
| Cancel an await edge only | Detaches observation without producer/resource ownership | Insufficient as an owner cancellation contract |
| Owned cancellation domains plus passive tokens | New scheduler/domain metadata and host propagation; explicit lifecycle and late-completion rules | Preferred design direction, not implemented |
| Kill a native thread | Breaks SQLite/allocator/lock invariants and cannot prove resource cleanup | Reject |

The cross-component design must specify domain identity/generation, source host
capability validation, scheduler admission and safe points, worker publication,
late settlement, request isolation, resource rollback and error observation before
implementation. Preserve current terminal-task release and component evidence
while replacing ownership at its actual boundary. No Rust changes are needed.

## Required ordinary-product gates

- A source-language owner cancellation trigger settles the affected task with
  the specified cause; it cannot be mistaken for terminal handle close.
- Cancel one of two concurrent requests and verify the sibling completes with
  correct status/body/headers and no cancelled-owner post-cancellation effect.
- Cover cancellation before dispatch, while waiting on native work, and racing
  completion. Retain operation/owner identities and verify no stale-slot settlement.
- Inflight DB cancellation retires or safely interrupts accepted work, rolls back
  owned uncommitted state, restores pool capacity and preserves committed state.
- Inflight FS work does not use freed arguments; HTTP disconnect cannot retain
  unbounded completed response/task roots.
- SIGTERM reaches both HTTP services and non-HTTP DB/FS automation; verify terminal
  process groups, joined workers, closed resources and reproducible final state.
- Test ordinary source, public artifact and clean installation against a Node
  control with the same externally specified cancellation/drain work. These are
  lifecycle correctness gates, not profiler timing or microbenchmark evidence.

This work benefits backend request isolation and automation cleanup. Explicit
owners and terminal receipts give agents verifiable repair boundaries. Placement
is the core scheduler/host ownership model with a bounded standard-library API;
complexity includes a domain table and authenticated propagation, not an adapter
around global cancellation. The active SQLite benchmark inputs remain frozen.

## Selected implementation contract for T01

Status: Design selected for implementation; no source cancellation API, domain registry or new safe point is implemented by this section. The v5 source/artifact product compiler now publishes the same immutable tables and retires frontend owners before execution. Cancellation must be implemented in the common ExecutionSession/scheduler/services, not in the retired declaration-only source compiler.

### Authority, identity and ownership

Use explicit source authority and passive tokens over a scheduler-owned cancellation-domain registry. A domain identity includes its execution owner, slot and generation. Its parent identifies derivation, not an await edge. Tasks and accepted native operations pin their domain until retirement. Domain slots cannot be reused while an operation, listener, child or live capability can still address that generation.

The proposed standard-library surface uses `CancellationSource` and `CancellationToken` as distinct opaque host capabilities. Proposed operations create a child source, obtain its token, request cancellation, inspect the immutable cause, run a callback within a token's domain, and join retirement. Names and signatures are proposals until source/host admission is implemented. Source construction/casts cannot fabricate a controller, upgrade a token or import a capability from another execution owner. Implement authenticated opaque host-type admission before exposing this surface; a public record containing an integer ID is not sufficient. No new grammar keyword is needed.

Cancellation records the first cause and closes descendant admission. Repeated requests are harmless. Awaiting a foreign producer does not transfer ownership or permit cancelling it. A callback run under a token creates owned descendants; if it merely returns an already-existing foreign Task, the wrapper observes that Task and does not acquire authority over its producer. This rule must be explicit in the generic callback/result bridge.

The [Go context implementation](https://go.dev/src/context/context.go) propagates cancellation through derived contexts and preserves the first cancellation cause; parent links and timer cleanup are part of the mechanism. VJ borrows explicit derivation and stable cause, while keeping task result observation separate from producer ownership.

### Separate state transitions

| State | New work | Future observation | Native inputs and leases | Retirement |
| --- | --- | --- | --- | --- |
| Active | Allowed at checked admission boundaries | Normal result/error | Pinned for every accepted operation | Not complete |
| Cancellation requested | Reject new owned effects and descendants | Pending work becomes cancelled at a defined safe point | Retained until operation acknowledgement | Not complete |
| Draining | No new owned work | Cancellation cause is stable; late success cannot overwrite it | Accepted blocking work completes or follows a verified interruption protocol | Wait for all work, children and cleanup |
| Quiescent | Rejected | Terminal observation remains available | No owned native operation or lease remains | Join completes |
| Released | Rejected | Stale generation is rejected | None | Slot can be reused only after all references disappear |


Future settlement and operation acknowledgement are distinct events. Closing a terminal observer handle may release that observation; it must not free a task slot, input roots or completion routing still pinned by native work. Joining a cancellation source must wait for resource retirement, not merely the cancelled Future state. Registry links use generation-checked IDs and explicit pins rather than bidirectional strong-pointer cycles.

### Effect and transaction boundaries

Cancellation linearizes at domain admission control. Every externally visible effect checks ownership before its admission; earlier accepted work can still finish according to its operation contract. Shared stores, host calls, task creation and native work admission cannot silently cross that boundary. Native compiled loops additionally require bounded polling or a cooperative execution budget. A native call that cannot poll, suspend or return cancellation cannot be declared cancellation-qualified merely because the interpreter polls.

SQL cancellation initially uses cooperative admission and draining; it does not kill a worker or blindly interrupt a shared connection. Transaction ownership must follow the accepted job. The commit-admission decision and cancellation decision must share a defined ordering: cancellation before commit admission rolls back uncommitted owned work before releasing the lease; commit already admitted is irrevocable and may complete. A lost response cannot justify undoing committed business state. The oracle must record which ordering occurred rather than accepting either final state after the fact. SQLite interruption can be added only with an authenticated active-job/connection lease and independent race evidence.

The [Tokio JoinHandle documentation](https://docs.rs/tokio/latest/tokio/task/struct.JoinHandle.html#method.abort) distinguishes abort request from completion and explains that started blocking work cannot be aborted that way. VJ borrows the retirement distinction; its shared native workers must retain inputs and drain safely. This does not choose Rust as an implementation language.

### Integration ownership

| Owner | Required implementation |
| --- | --- |
| Scheduler/domain registry | Generation-checked domains; parent/child membership; first cause; task/native-work pins; explicit active/retiring transitions |
| Checked compiler/native executor | Correct current-domain propagation; polling/effect boundaries; typed callback result bridge; no raw syntax references in runtime ownership |
| Task result/await machinery | Observe cancelled result without adopting producer ownership; preserve cause; unlink observers; delay slot reuse until native pins retire |
| HTTP dispatcher | A distinct domain for every request; disconnect cancels that domain; sibling and listener domains remain live; drain keeps completion roots until acknowledgement |
| DB/FS/bcrypt services | Register accepted operation IDs and input roots before dispatch; cancelled late completion cannot settle a reused task; cleanup acknowledgement releases the pin |
| Transaction lease | Commit/cancel ordering, rollback of uncommitted owned work, restoration before reuse; no cross-request interrupt |
| Standalone process policy | Session root covers HTTP and non-HTTP work; signal handler only notifies; shutdown admission stops new work and joins/drains services on the owner thread |
| Standard library/host admission | Distinct authenticated controller/token capabilities; invalid, stale and foreign-owner rejection; source syntax and error observation validated before publication |


The existing HTTP drain can serve as a service-retirement mechanism after ownership is integrated. Scheduler-wide cancellation remains session teardown. Neither is exposed as a request cancellation wrapper. The new domain protocol must cover normal product source and artifacts through the common runtime; there is no source-only workaround.

### Implementation and verification order

1. Implement the domain registry and operation-pin protocol, with malformed/stale/foreign IDs and concurrent cancellation/completion gates. No source support claim yet.
2. Propagate exact domain ownership through task admission, native invocation and await observation; qualify typed-slot and native safe points.
3. Integrate native operation acknowledgement and transaction commit admission. Validate cancellation while queued, running and completing, including rollback and pool restoration.
4. Expose authenticated standard-library capabilities and ordinary source triggers; verify complete static checking before effects and opaque-authority rejection.
5. Attach request domains and uniform standalone root shutdown; verify sibling isolation and non-HTTP automation teardown.
6. Repeat each ordinary product gate for source, artifact and relocated installation; then acquire equivalent Node workloads and publish cancellation overhead and latency.

Each acquisition must preserve command/input/binary identities, the cancellation/admission/completion ordering, exact response or error contracts, persistent state and terminal process groups. Components establish only the implemented boundary; the public T01 row remains incomplete until all applicable product gates pass.

### Product disposition

Backend/automation benefit is request isolation and deterministic retirement of accepted work. Agent benefit is an explicit owner, cause and terminal condition that can be tested without guessing from a closed socket. Placement is scheduler/native-service ownership in core/runtime, capabilities in the standard library and HTTP policy in its package. Complexity cost is the domain registry, native pins, effect boundaries and typed host admission. Existing ordinary-product v5 correctness does not establish any of these new cancellation guarantees.

## Internal registry checkpoint (2026-10-08)

`engine/cpp/include/vj/cancellation_domains.hpp` implements authenticated registry/domain identities, first-cause cancellation, intrusive subtree membership, separate task/native/capability pins, and resource quiescence distinct from identity release. Live child capability references cannot block parent resource quiescence, but live child identity links still prevent parent slot reuse. The registry has one scheduler-thread owner; worker acknowledgement must be posted to that owner.

[ASan/UBSan component evidence](../plan/evidence/cpp-cancellation-domain-v3-20261007T233416Z/README.md) passes the selected identity, lifecycle, sibling-reuse and deep-tree tests. Registry allocation-failure atomicity is reviewed rather than fault-injected. The standalone CMake target is registered; the CMake product has not been rebuilt for this component.

No scheduler, service or standard-library consumer is wired yet. All public T01 source/artifact/installation and native-operation gates remain open. Next implement exact scheduler task-domain ownership, then accepted native-operation pins and acknowledgement; awaiting another task must continue to observe rather than adopt its producer domain.

## Scheduler session-root integration checkpoint (2026-10-08)

[Three ASan/UBSan CMake gates](../plan/evidence/cpp-scheduler-cancellation-v3-20261007T234614Z/README.md) pass for registry, typed-slot scheduler and database service. The scheduler creates one root cancellation domain, retains task and native-work pins separately, inherits producer membership, preserves native-pending slots across cancellation/GC, and accepts late completion acknowledgement without replacing cancelled observations. Global teardown cannot reenter while execution borrows frames. Database terminal observers no longer receive newly minted resource capabilities.

[Ordinary product correctness](../plan/evidence/cpp-cancellation-product-20261007T234736Z/README.md) passes121 semantic commands/32 static checks,1,116 D14K reads and32 post cases, with42 Rust inputs unchanged. A fresh performance acquisition is separate; old-version ratios do not qualify this new runtime.

This is not per-request ownership or a public source trigger. Native service cleanup ordering, transaction commit/cancel linearization, compiled-loop safepoints, capability admission, HTTP isolation, non-HTTP shutdown and source/artifact/installed cancellation remain required. Scheduler quiescence is not itself proof of complete resource retirement. Service owners still must drain before scheduler destruction.


## Standalone automation ownership revalidation

Current source inspection reconfirms two HTTP-dependent gates in `SessionHostCatalogue`: `run` installs `ProcessShutdown` only when the standalone policy and `http_` are both present; `pump` applies signal-driven draining only when an HTTP service is started. Database/filesystem/bcrypt services can otherwise create and drive the same host loop without that signal owner. Signal behavior therefore depends on the service catalogue rather than the standalone execution contract. This is an owning-boundary defect, not a database throughput conclusion.

Changing only the installation condition is insufficient. Installing a handler changes the operating system's default termination behavior, while the existing non-HTTP pump has no corresponding owner cancellation/admission/drain transition. It could capture termination without stopping producer work. [Node signal events](https://nodejs.org/api/process.html#signal-events) document removal of default termination behavior after signal listener installation. [Go NotifyContext](https://pkg.go.dev/os/signal#NotifyContext) ties notification to an explicit cancellation owner and provides a stop operation that unregisters signal behavior; this supports the owner/retirement separation already selected for VJ. Neither mechanism proves arbitrary native work is immediately interrupted.

The replacement must couple signal ownership, cooperative execution boundaries and native retirement: the standalone session root receives the cause, stops new descendant/effect admission, drains accepted operations under their existing input/resource pins, and restores the previous signal policy only when the drive owner retires. HTTP listener closure is one service action in that transition. It cannot define the root transition. Embedding remains an explicit opt-in process policy. CPU-only native loops need bounded polling before a captured signal can be claimed responsive.

Acceptance must compare otherwise equivalent automation programs with and without unused HTTP imports, ordinary source/artifact and relocated installation, and queued/running/completing native work. Record signal receipt, admission decision, completion acknowledgement, final state, process exit and resource ownership. These source findings and design constraints are not implemented product acceptance. The current scored application generation remains frozen.
