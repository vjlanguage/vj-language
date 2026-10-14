# VJ Language Foundation Long-Term Task List

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29
**Status:** Current project foundation priority
**Scope:** VJ language, runtime, standard library, tooling, and product
validation
**Language:** English is required for task names, execution notes, evidence,
and completion records.

This document is the long-term execution queue for VJ's language foundation.
Each parent task is divided into ordered subtasks. A parent task is not
complete until every required subtask and its acceptance evidence are complete.

## 1. Product goal

VJ is a simple, gradual, general-purpose language for building servers, games,
desktop applications, compiler tools, automation, and native products. Web
development is one possible use, not the language identity.

The plan is divided into five stages:

1. VJ source-level tasks and concurrency;
2. public standard-library productization;
3. GC, performance, and runtime observability;
4. server, game, and compiler-tool product validation;
5. release, ecosystem, and language-evolution governance.

The completed `VJLANG-FOUNDATION-001..016` contract is the baseline. This
document does not reopen that completed scope.

## 2. Execution rules

1. Start with a concrete product problem and a reproducible fixture.
2. Prefer a library/API over new syntax when the existing language can express
   the behavior clearly.
3. Fix the owning root cause. Do not add compatibility shims, aliases,
   wrappers, or fallback paths to hide a language or runtime defect.
4. Preserve VM/native semantic parity.
5. Every implementation task must cover positive, negative, cross-module,
   VM/native, and product-shaped tests where applicable.
6. Every task must update the owning contract, documentation, editor/tooling
   surfaces, and naming checks when those surfaces are affected.
7. Select the earliest unchecked parent task in document order. Do not skip
   ahead because a later task is easier.
8. A measurement is an observation of the tested environment, not a portable
   guarantee unless the portability claim is separately verified.
9. New language work must pass
   `docs/plan/vj-language-foundation-change-gate-2026-07-29.md`.
10. Each completed parent task must have an independently reviewable change
    record.

## 3. Current baseline

- [x] Language identity, complexity budget, and type boundaries are frozen.
- [x] Generics, interfaces, enums, pattern matching, function types, and
      operator capabilities have defined boundaries.
- [x] `Map`, `Set`, errors, `defer`, modules, packages, and FFI have foundation
      contracts.
- [x] VM/native semantic parity has a maintained matrix and checker.
- [x] GC, debugger, profiler, formatter, LSP, and test runner have foundation
      coverage.
- [x] Minimal server, game, and compiler-tool product fixtures exist.
- [x] VJ source-level task/concurrency APIs now have a stable first public
      library surface through `std.task`; Node-aligned `async`/`await` + Promise
      mechanism is owned by `docs/plan/vj-language-async-await-contract-2026-07-31.md`
      (Closed 2026-07-31) and remains orthogonal to `std.task`.
- [x] Stage Two covered `std.*` path, Stage Three perf/GC gates, and Stage
      Five clean-install / quality acceptance are closed for their LT scopes.
- [x] Remaining Stage Two deferred rows are triaged by stdlib layering
      (`L1` foundation vs `L2` Driver SPI vs `L4` ecosystem) in
      `vj-language-stdlib-layering-deferred-triage-2026-07-30.md`; they are
      not an unchecked LT-001…045 backlog.

## 4. Stage One — VJ source-level tasks and concurrency

**Stage exit goal:** VJ source code can express tasks, waiting, cancellation,
failure propagation, and shutdown with a small, explicit model. `std.task`
remains the opaque-handle concurrency library; Node-aligned `async`/`await` +
Promise (Closed 2026-07-31) is orthogonal and must not redefine VJ as a
browser/Web product.

### VJLANG-LT-001 — Define the task model

**Status:** Complete. Evidence: [VJ Language Task Model Contract](vj-language-task-model-contract-2026-07-29.md).

Ordered subtasks:

- [x] **001.1 Inventory existing runtime and native async capabilities.**
  Record executor, future, cancellation, shutdown, worker, and ownership
  behavior from the actual implementation.
- [x] **001.2 Write three product reproductions.** Define one server request,
  one game resource load, and one compiler-tool batch operation that need
  asynchronous work.
- [x] **001.3 Choose the public abstraction.** Decide the relationship between
  synchronous functions, tasks, futures, host callbacks, and closures.
- [x] **001.4 Reject unnecessary models.** Record why Promise chains, implicit
  threads, detached background tasks, channels, or actor syntax are not part of
  the first model.
- [x] **001.5 Publish the task-model contract.** Include lifecycle, ownership,
  waiting, failure, cancellation, and shutdown rules.
- [x] **001.6 Verify the contract.** Run design review plus a parser/semantic
  impact review and record the owner and evidence command.

Verification: `zig build test-async` passed with `61/61` tests. The contract
maps the current native runtime to server, game, and compiler-tool workloads,
and explicitly records that VJ-source reproductions are blocked until the
public task API is designed. No unsupported async syntax was added.

Acceptance: a stable task-model document exists, the three reproductions are
executable or explicitly blocked by a documented missing owner capability, and
no syntax is added before the model is accepted.

### VJLANG-LT-002 — Design the public VJ task API

**Status:** Complete. Evidence: [VJ Public Task API Contract](vj-language-task-api-contract-2026-07-29.md) and [design prototype](vjTaskApiPrototype.vj).

Ordered subtasks:

- [x] **002.1 Specify creation and invocation.** Define task creation,
  closure capture, arguments, return values, and synchronous alternatives.
- [x] **002.2 Specify waiting and result access.** Define single wait,
  repeated wait, result typing, and behavior after completion.
- [x] **002.3 Specify cancellation and timeout.** Define cooperative versus
  forced cancellation and timeout ownership.
- [x] **002.4 Specify handle ownership.** Define copy, move, drop, GC reachability,
  and shutdown behavior for task handles.
- [x] **002.5 Specify diagnostics.** Add errors for invalid waits, closed
  executors, double completion, invalid cancellation, and abandoned tasks.
- [x] **002.6 Prototype the smallest API.** Prove the API with VJ examples
  before committing to new core syntax.

Acceptance: the API is expressible in documented VJ code, its lifecycle is
unambiguous, and the change-gate review explains why existing library APIs are
insufficient if syntax is proposed.

Verification: `$VJ_ARTIFACT_ROOT/bin/vj lex docs/plan/vjTaskApiPrototype.vj` and
`$VJ_ARTIFACT_ROOT/bin/vj dump --ast docs/plan/vjTaskApiPrototype.vj` both passed. The
prototype is explicitly design-only because `std/task` is not implemented yet;
no unsupported runtime claim or core async syntax was added.

### VJLANG-LT-003 — Freeze the concurrency error model

**Status:** Complete for error-model scope. Evidence: [VJ Task Error and Outcome Contract](vj-language-task-error-contract-2026-07-29.md). VJ-source diagnostic propagation remains a downstream implementation gate for `VJLANG-LT-005` and `VJLANG-LT-006`.

Ordered subtasks:

- [x] **003.1 Classify task outcomes.** Separate success, ordinary failure,
  cancellation, timeout, executor failure, and process shutdown.
- [x] **003.2 Define propagation.** Decide which outcomes are returned values,
  thrown errors, or explicit task states.
- [x] **003.3 Define aggregation.** Specify behavior for multiple task failures,
  partial success, and parent-task cancellation.
- [x] **003.4 Define diagnostics and source locations.** Ensure task failures
  retain useful VJ stack and source information.
- [x] **003.5 Add negative fixtures.** Cover forgotten waits, invalid state
  transitions, cancellation races, timeout races, and closed executors.
- [x] **003.6 Update the error/resource contract.** Keep task resources aligned
  with `throw/catch`, `defer`, and explicit ownership.

Acceptance: every task outcome has one documented meaning and executable
positive/negative evidence.

Current verification: `zig build test-async` passes `61/61`, including the
post-shutdown admission regression, cancellation/resolve race, timeout
non-terminal behavior, completion-before-deadline, and cancellation-before-
deadline races. The contract explicitly requires original VJ thrown values and
traces to survive the future boundary, and requires unknown source metadata to
remain unknown rather than fabricated. Public VJ-source propagation is deferred
to the implementation gates `VJLANG-LT-005` and `VJLANG-LT-006`.

### VJLANG-LT-004 — Freeze scheduling and resource semantics

**Status:** Complete. Evidence: [VJ Scheduling and Resource Contract](vj-language-scheduling-resource-contract-2026-07-29.md).

Ordered subtasks:

- [x] **004.1 Define executor configuration.** Specify worker count, single
  worker mode, queue behavior, and nested task behavior.
- [x] **004.2 Define blocking behavior.** Specify how blocking I/O, CPU work,
  and host callbacks interact with workers.
- [x] **004.3 Define shutdown.** Specify graceful shutdown, cancellation during
  shutdown, join behavior, and repeated shutdown.
- [x] **004.4 Define resource ownership.** Cover sockets, files, database
  connections, native handles, and task-captured resources.
- [x] **004.5 Define game-loop use.** Specify how a frame loop can poll or await
  work without hidden frame stalls.
- [x] **004.6 Add lifecycle stress tests.** Exercise multiple workers,
  single-worker mode, nested work, shutdown, and resource cleanup.

Verification: `zig build test-async` passes `61/61` tests. The runtime now
normalizes zero worker/queue configuration, rejects concurrent run ownership,
waits for an active run path before destruction, cancels queued tasks during
shutdown, releases queued task arguments exactly once, and covers single-worker
nested submission without synchronous child waiting. The English scheduling
and resource contract records the blocking, game-loop, shutdown, and external
resource rules. No actual work-stealing guarantee or public VJ `std.task`
implementation is claimed.

Acceptance: scheduling and ownership behavior is deterministic enough for the
three product classes and has no silently detached work.

### VJLANG-LT-005 — Connect the native async runtime to the VJ API

Ordered subtasks:

- [x] **005.1 Define the language/runtime ABI boundary.** Map VJ values,
  closures, errors, cancellation, and handles to the existing C ABI.
- [x] **005.2 Implement the owning runtime path.** Integrate through the
  semantic/runtime owner instead of adding a standard-library bypass.
  - [x] **005.2.1 Add the VM owner-thread task runtime state.** Give each VM an
    owning task executor, transport queue, and explicit owner-thread check.
  - [x] **005.2.2 Marshal native transport callbacks into the VM queue.** The
    native callback may enqueue work, but it must never invoke a VJ callable.
  - [x] **005.2.3 Execute queued scalar calls through the VM call owner.** Root
    the callable and arguments through the existing VM root set and complete a
    native future only after owner-thread invocation.
  - [x] **005.2.4 Register the owner bridge through the official VJ-facing
    path.** `std.task` exposes the thin `pump` and `isOwnerThread` surface;
    VM/runtime ownership remains in the owning layer. Full `Task<T>` behavior
    remains gated by later handle and wait/result tasks.
  - [x] **005.2.5 Expose native task creation through an opaque VJ task
    handle.** Add the smallest non-integer VJ-facing handle and `std.task`
    creation path; preserve owner/runtime ownership and do not expose a raw
    `VjFuture*` or native pointer to VJ code.
- [x] **005.3 Add ownership and GC roots.** Ensure task-captured values and
  native handles remain live exactly as required.
  - [x] **005.3.1 Add a future owner finalizer.** Keep the VM task runtime
    alive through the final future reference, including pending and cancelled
    futures.
  - [x] **005.3.2 Track future result roots.** Keep heap-backed results in the
    VM root set until their future ownership is released.
  - [x] **005.3.3 Defer non-owner result release.** Queue cross-thread release
    requests and apply them only on the VM owner thread.
  - [x] **005.3.4 Preserve original VJ error values and captured native
    handles.** Complete the error/root record before exposing `Task<T>`.
    - [x] **005.3.4.1 Preserve the original VJ thrown value.** Store the
      value in the task error record and release its VM root through the same
      owner-thread path as result values.
    - [x] **005.3.4.2 Record captured native handles.** Define explicit
      retain/release behavior for file, socket, database, and other native
      resources captured by a task. VM-managed file wrappers now receive an
      explicit task capture record; raw database/network/native-runtime
      integer handles are explicitly not reinterpreted as task-owned resources
      until a typed wrapper or owner-registration API exists. See [VJ Task
      Captured Native Handle Ownership](vj-language-task-handle-ownership-2026-07-29.md).
- [x] **005.4 Add ABI and lifecycle tests.** Cover creation, completion,
  failure, cancellation, timeout, and shutdown.
  - [x] **005.4.1 Verify task creation and owner-thread completion.** Confirm
    admission, pending state, owner pumping, exactly one callback invocation,
    and one terminal future outcome.
  - [x] **005.4.2 Verify failure and original error propagation.** Confirm
    runtime failure, original VJ error value, error ownership, and cleanup.
  - [x] **005.4.3 Verify external cancellation before owner pumping.** Confirm
    cancellation prevents invocation and releases task roots exactly once.
  - [x] **005.4.4 Verify timeout does not create a stale result.** Confirm a
    timed-out observation is non-terminal and a later owner pump produces one
    valid terminal outcome.
  - [x] **005.4.5 Verify shutdown with pending and running work.** Confirm
    queued work is cancelled, running work is joined, and repeated teardown
    cannot double-release futures, roots, or native capture records.
- [x] **005.5 Verify unsupported signatures fail closed.** Do not silently
  reinterpret unsupported FFI or callback types.
  - [x] **005.5.1 Reject a non-callable task callee.** Return a terminal VJ
    error instead of treating arbitrary values as callable or invoking a
    fallback path.
  - [x] **005.5.2 Reject native arity/signature mismatches.** Preserve the
    existing native-call contract and release task roots when admission or
    invocation fails.
  - [x] **005.5.3 Verify unsupported callback and raw-handle shapes.** Keep
    untyped FFI/native handles outside task ownership until an explicit typed
    registration contract exists.

Verification for 005.1: [VJ Task ABI Boundary Contract](vj-language-task-abi-contract-2026-07-29.md) freezes the VM-thread, GC, opaque-payload, closure, error, cancellation, and handle mappings. `zig build test-async` passes `61/61`, including lossless representative VJ value bit-pattern transport, and `zig build test-native-runtime-strings` passes `322/322`, including async payload ownership, closure capture lifetime, nested aggregate roots, and cleanup re-entry. The contract explicitly leaves formal VJ closure invocation/marshalling to 005.2 and VM closure/GC integration to 005.3–005.5.

Progress for 005.2.1–005.2.5: [VJ VM Owner-Thread Task Bridge](vj-language-task-owner-bridge-2026-07-29.md) implements the owner-thread queue, native transport handoff, scalar and heap-result invocation, VM-owner TLS, opaque `VJ_OBJ_TASK` handles, `std.task.spawn`, and `std.task.isTask`. The focused VM suite passes `72/72`, and `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTaskOwnerBridge.vj` succeeds. Full waiting, result, and cancellation methods remain later `VJLANG-LT-006` work.

Progress for 005.3.1–005.3.4.2: [VJ Task Result and GC Ownership](vj-language-task-gc-ownership-2026-07-29.md) implements future owner finalization, heap-result root tracking, deferred non-owner release, VM-detach cleanup, preservation of the original thrown VJ value, and explicit capture records for VM-managed file wrappers. `zig build test-vm` passes `65/65`, `zig build test-async` passes `61/61`, and `zig build` succeeds. Raw integer database/network/native-runtime handles remain explicitly outside task capture until typed ownership is added.

Progress for 005.4.1: `vm_task_owner_bridge` now proves pending admission, no callback before owner pumping, exactly one callback invocation, one terminal completion, and no second invocation on a later pump. `zig build test-vm` passes `65/65`.

Progress for 005.4.2: `vm_task_bridge_preserves_original_error_value` now proves the task reaches the rejected terminal state, preserves the original thrown VJ value, releases that root after a future release from a non-owner thread, and leaves no queued work for a later owner pump. `zig build test-vm` passes `65/65`.

Progress for 005.4.3: `vm_task_bridge_cancels_before_owner_pump` proves external cancellation reaches the cancelled terminal state before owner pumping, prevents native invocation, and leaves no task root after the transport queue is drained. `zig build test-vm` passes `66/66`.

Progress for 005.4.4: `vm_task_bridge_timeout_then_owner_completion` proves a bounded wait returns timeout while the future remains pending, does not invoke the callable, and still allows one valid owner-thread completion afterward. `zig build test-vm` passes `67/67`.

Progress for 005.4.5: `vm_task_bridge_shutdown_cancels_pending_work` proves VM shutdown cancels pending task work, prevents owner invocation, and safely releases an externally held future. The executor running-task join path remains covered by `executor_shutdown_allows_running_task_to_finish` in `zig build test-async`. Current results: `zig build test-vm` `68/68`; `zig build test-async` `61/61`.

Progress for 005.5.1: `vm_task_bridge_rejects_non_callable_callee` proves an integer callee is rejected with `VJ_RESULT_TYPE_ERROR` and the existing `Can only call functions and closures` diagnostic; no fallback invocation or retained VM root remains. `zig build test-vm` passes `69/69`.

Progress for 005.5.2–005.5.3: `vm_task_bridge_rejects_native_arity_mismatch` proves native signature mismatch fails with `VJ_RESULT_ARITY_ERROR` before callback invocation; `vm_task_bridge_does_not_reinterpret_raw_integer_handles` proves an integer remains an ordinary VJ scalar and is not silently treated as a native resource handle. Typed FFI/callback registration remains a later API task. `zig build test-vm` passes `71/71`.

Progress for 006.1: `VJ_OBJ_TASK` is a GC-managed opaque object owning one future reference. Task values use stable object identity for equality, remain truthy while present, report runtime type `task`, and are recognized through `std.task.isTask`. The VJ smoke verifies identity/truth behavior; `zig build test-vm` passes `71/71`, and the VJ task smoke succeeds.

Progress for 006.2.1: `std.task.state()` and `std.task.isReady()` perform nonblocking atomic future-state reads. The VJ smoke verifies `pending` before owner pumping and `ready` afterward, with no implicit wait or cancellation; `zig build` succeeds and the VJ task smoke passes.

Progress for 006.2.2: `std.task.waitFor(handle, timeoutMs)` drives the owner queue within a bounded deadline, returns the completed VJ result, and preserves the future's terminal state. A zero timeout remains a nonblocking observation; the underlying future timeout contract remains green in `zig build test-async` (`61/61`).

Progress for 006.2.3: repeated `std.task.waitFor` calls return the same successful result, while `vm_task_bridge_preserves_original_error_value` observes the same rejected future and original VJ error value twice before release. `zig build test-vm` passes `71/71`, and the VJ task smoke succeeds.

Progress for 006.3.1: `std.task.cancel()` and `std.task.isCancelled()` expose the future's single-winner cancellation transition through the opaque handle. The VJ smoke covers pending cancellation and completed-task rejection; `vm_task_bridge_cancels_before_owner_pump` confirms no callback invocation and exact root cleanup. `zig build test-vm` passes `71/71`.

Progress for 006.3.2: cancelled task handles remain `cancelled` after owner queue draining, never invoke the callable, and release their call roots exactly once. The VJ smoke and `vm_task_bridge_cancels_before_owner_pump` both verify this behavior.

Progress for 006.3.3: `std.task.waitFor` maps an expired deadline to the
machine-readable `VJ_RESULT_TASK_TIMEOUT` / `TASK_TIMEOUT` result instead of
generic runtime error text. Timeout remains an observation and does not change
the underlying task state.

Progress for 006.3.4: the VM bridge now races external cancellation against
owner-thread invocation for 100 attempts. Each attempt has exactly one
terminal winner: cancelled tasks are never invoked, while resolved tasks retain
their result and reject cancellation. A claimed task exposes the explicit
`running` state, so cancellation cannot win after invocation starts. Repeated
terminal reads remain stable; `zig build test-vm` passes `72/72`.

Progress for 006.4.1: VM GC now marks heap values retained by completed task
futures, including successful results and original thrown error payloads. The
regressions collect during both ownership windows and verify release remains
deferred until the future is released; `zig build test-vm` passes `73/73`.

Progress for 006.4.2: queued task callee/argument roots now have a regression
covering an array → closure → upvalue → captured-array graph. GC runs after
queue admission and before owner execution, then the callback observes the
complete captured graph; `zig build test-vm` passes `74/74`.

Progress for 006.4.3: an opaque task handle can be collected while the queued
future and executor still own the work. The executor remains live, the task is
not implicitly cancelled, and owner pumping completes the result; the focused
VM suite passes `75/75`.

Progress for 006.5.1: deterministic one-shot failure hooks cover promise,
call-record, callee-root, argument-root, transport, and public task-handle
allocation boundaries. Every injected path cancels or rejects closed, leaves
no VM roots or queued invocation, and the next healthy submission succeeds;
`zig build test-vm` passes `76/76`.

Progress for 006.5.2: an injected callable failure produces a stable rejected
future with `VJ_RESULT_RUNTIME_ERROR`, preserves the diagnostic, never invokes
the callable, exposes no fabricated original value, and returns the same error
on repeated observation; `zig build test-vm` passes `77/77`.

Progress for 006.5.3: closing the executor at the real admission boundary
rejects the queued call, cancels its future, releases all VM roots, and invokes
no callable; `zig build test-vm` passes `78/78`.

Progress for 006.5.4: VM task transitions now verify idempotent cancellation,
completion-after-cancellation rejection, repeated terminal result observation,
and invalid-handle wait rejection; `zig build test-vm` passes `79/79`.

Acceptance: native task behavior is reachable through the official VJ path and
all ownership transitions are tested.

### VJLANG-LT-006 — Implement the VM task path

Ordered subtasks:

- [x] **006.1 Add VM task values or handles.** Define representation, equality,
  truth behavior, and type diagnostics.
  - [x] **006.1.1 Define the opaque VM task representation.** Represent a task
    as a managed VJ heap object owning one future reference; do not expose a
    pointer or integer encoding to VJ code.
  - [x] **006.1.2 Define task equality and truth behavior.** Make identity and
    boolean conversion deterministic without inspecting native future state.
  - [x] **006.1.3 Add task type diagnostics.** Make task values identifiable
    through the language's normal type boundary and reject invalid task
    operations with actionable errors.
- [x] **006.2 Implement waiting.** Preserve VM stack, closure, and exception
  semantics across suspension or polling.
  - [x] **006.2.1 Add nonblocking task state polling.** Observe pending and
    completed states without mutating VM execution; failed and cancelled state
    rows will be exercised when their public transitions land in 006.3.
  - [x] **006.2.2 Add owner-safe wait-for observation.** Expose bounded waiting
    over the opaque handle without turning timeout into cancellation.
  - [x] **006.2.3 Preserve repeated result and error observation.** Keep
    terminal values/errors available while the task handle remains live.
- [x] **006.3 Implement cancellation and timeout.** Ensure cleanup runs exactly
  once and cancellation cannot create a stale result.
  - [x] **006.3.1 Add public task cancellation.** Cancel queued work through
    the opaque handle and report whether the transition won the race.
  - [x] **006.3.2 Verify cancelled state and no invocation.** Ensure cancelled
    tasks cannot start later and their captured roots release exactly once.
  - [x] **006.3.3 Define timeout error mapping.** Keep timeout an observation
    unless an explicit cancellation operation is requested.
  - [x] **006.3.4 Verify cancellation and completion races.** Ensure one
    terminal winner and stable repeated state/result observation.
- [x] **006.4 Integrate GC roots.** Cover suspended frames, closures, results,
  errors, and executor references.
  - [x] **006.4.1 Mark completed task result roots during VM GC.** Keep heap
    results and preserved error payloads alive while their future owns them.
  - [x] **006.4.2 Verify queued closures and captured values across GC.**
  - [x] **006.4.3 Verify task-handle and executor lifetime during GC.**
- [x] **006.5 Add VM failure injection.** Exercise allocation failure, task
  failure, executor closure, and invalid state transitions.
  - [x] **006.5.1 Inject task-path allocation failure.** Verify promise,
    queued-call, task-handle, and root cleanup when each task-owned allocation
    fails.
  - [x] **006.5.2 Inject task callable failure.** Preserve the original VJ
    error value and release its roots exactly once.
  - [x] **006.5.3 Inject executor closure during admission.** Reject work after
    shutdown without retaining calls, futures, or VM roots.
  - [x] **006.5.4 Verify invalid task state transitions.** Cover repeated
    cancel, completion-after-cancel, repeated completion, and invalid waits.

Acceptance: VM execution is complete for the chosen API and has focused tests
for values, errors, resources, and GC interaction.

### VJLANG-LT-007 — Implement the native task path

Ordered subtasks:

- [x] **007.1 Lower the same VJ task operations to native execution.**
  - [x] **007.1.1 Define the native task handle ABI.** Choose the native
    opaque representation, owner/runtime lifetime, and callable submission
    boundary without reusing VM object pointers.
  - [x] **007.1.2 Lower native task creation and owner scheduling.** Implement
    `pump`, `isOwnerThread`, and `spawn` through declared native runtime symbols.
  - [x] **007.1.3 Lower native state, wait, and cancellation operations.**
    Implement `isTask`, `state`, `isReady`, `waitFor`, `cancel`, and
    `isCancelled` on the same handle ABI.
  - [x] **007.1.4 Verify native callable ownership and cleanup.** Cover native
    closure capture, result/error ownership, and executor lifetime.
- [x] **007.2 Match VM result and error semantics.**
  - [x] **007.2.1 Match successful scalar and aggregate result transport.**
    Verify that native task results preserve the VJ value representation and
    ownership rules used by the VM path.
  - [x] **007.2.2 Match rejected task error taxonomy and payloads.** Preserve
    the observable error kind, message, and original VJ error value.
  - [x] **007.2.3 Match repeated reads and invalid-handle behavior.** Verify
    repeated successful and failed reads, zero-timeout observations, and
    invalid native task tokens without dereferencing foreign memory.
    - [x] **007.2.3.1 Verify native repeated reads and invalid tokens.**
      Repeated rejected waits preserve an exception payload; unknown tokens
      return deterministic invalid results without foreign-memory access.
    - [x] **007.2.3.2 Fix VM rejected-future terminal-state timing.** Ensure
      the first rejected wait leaves the future terminal before a second
      zero-timeout observation, then add VM/native parity coverage.
- [x] **007.3 Match cancellation, timeout, and shutdown semantics.**
  - [x] **007.3.1 Match cancellation admission and single-winner rules.**
    Cancellation before owner execution prevents invocation, reaches the
    cancelled terminal state, and cannot be overwritten by a later pump.
  - [x] **007.3.2 Match timeout as a non-terminal observation.** A timed-out
    wait must not cancel or complete the task; later owner execution must
    still be able to produce the same result or rejection on both paths.
  - [x] **007.3.3 Match shutdown and abandoned-handle cleanup.** Shutdown must
    settle pending work deterministically and release task/callable/future
    ownership without leaks.
  - [x] **007.3.4 Add cancellation/timeout/shutdown parity matrix rows.**
    Cover VM and native execution, repeated observations, and owner-pump
    boundaries in one machine-checked source-level matrix.
    - [x] **007.3.4.1 Add deterministic source-level parity rows.** Cover
      pending state, zero-timeout observation, successful completion, and
      cancellation before and after the owner pump on VM and native.
    - [x] **007.3.4.2 Add bounded positive-timeout and shutdown rows.** Keep
      timeout deadlines and runtime shutdown assertions deterministic without
      relying on scheduler luck.
- [x] **007.4 Verify single-worker and multi-worker behavior.**
  - [x] **007.4.1 Verify the single-owner worker boundary.** Non-owner
    threads cannot pump or execute native owner-queue work; owner execution
    remains deterministic.
  - [x] **007.4.2 Record the native owner-only boundary.** `std.task` does
    not claim multi-worker callable execution; non-owner threads cannot pump
    the queue. A future true multi-worker scheduler must be a separate API
    with explicit value/VM ownership rules.
  - [x] **007.4.3 Verify VM executor cancellation races.** Existing VM race
    coverage proves one terminal winner across repeated owner/canceller races.
- [x] **007.5 Verify supported native targets and record unavailable targets.**
  - [x] **007.5.1 Verify the current native-host baseline.** Confirm the
    current host target, default build, native task smoke, and the exact
    evidence class this host can provide.
  - [x] **007.5.2 Verify the supported cross-target build matrix.** Check each
    declared Linux/macOS target through its real build wrapper and classify
    compile/package evidence separately from native execution evidence.
  - [x] **007.5.3 Record unavailable or deferred targets.** Document missing
    host SDKs, LLVM slices, runtime environments, and physical-host evidence
    without treating a rejected or unverified target as supported.
  - [x] **007.5.4 Add target-specific native task smoke coverage.** Run the
    same task lifecycle smoke on every target with executable evidence and
    retain a separate packaging-only result where execution is unavailable.
    - [x] **007.5.4.1 Run the smoke on the first-class macOS ARM64 release
      artifact.** Use the target-specific installed `vj` binary, not only the
      developer-host binary.
    - [x] **007.5.4.2 Record packaging-only results for unavailable targets.**
      Preserve the exact target build outcome and do not substitute emulation,
      simulation, or a host binary for runtime evidence.
      - [x] **007.5.4.2.1 Record current-host fail-closed outcomes.** Capture
        the exact rejection for macOS x86_64 and both Linux targets when the
        current host lacks target-compatible LLVM/toolchains.
      - [x] **007.5.4.2.2 Verify an external-toolchain packaging-only artifact.**
        When a target SDK/toolchain is available, build and inspect the target
        bundle while keeping runtime smoke evidence explicitly unverified
        until a matching target environment is available.
    - [x] **007.5.4.3 Define the promotion evidence for each deferred target.**
      Require target-native artifact, task smoke, and runtime proof before
      changing its support classification.
      - [x] **007.5.4.3.1 Require target-native artifact and dependency
        closure.** The exact target wrapper must produce the artifact and its
        staged dependency graph must pass the target checks.
      - [x] **007.5.4.3.2 Require target-specific native task smoke.** Build
        and run the lifecycle parity source with the target artifact, not a
        host binary, emulator, or simulation.
      - [x] **007.5.4.3.3 Require matching-host runtime proof.** A target is
        promoted to first-class only after its matching OS/architecture host
        runs the shipped smoke and records runtime evidence.
- [x] **007.6 Add native relocation and clean-build checks.**
  - [x] **007.6.1 Define the relocation invariant.** A staged bundle must
    resolve its compiler, linker, runtime libraries, native stdlib object,
    and task ABI metadata from the relocated bundle rather than the checkout,
    current directory, developer PATH, or build cache.
  - [x] **007.6.2 Add a clean-environment relocated task smoke.** Copy a
    target stage to a fresh path, run with an empty environment and no usable
    PATH, place invalid checkout-like native inputs beside the working
    directory, and compile/run both task lifecycle fixtures.
  - [x] **007.6.3 Verify the check on each target-native stage.** Record
    target-specific results and keep unavailable-target results separate from
    native execution evidence.

Acceptance: the same VJ source produces equivalent observable behavior on VM
and supported native targets.

Progress for 007.6: the release manifest now includes `std/task.vj`, closing
the missing public-module edge that was invisible from the checkout but failed
after relocation. `scripts/checks/workflow/check_vj_task_native_relocation.sh` copies a target
stage to a fresh path, runs with an empty environment and unusable PATH, adds
invalid checkout-like archives and native objects beside the working directory,
and compiles/runs both task lifecycle fixtures through the relocated `vj`.
The check passed on the macOS ARM64 stage and the matching Linux ARM64 stage;
both included successful native execution rather than only module resolution.

Progress for 008.1: `scripts/checks/workflow/check_vj_task_success_result_matrix.sh` now runs
the scalar/repeatable-result parity fixture and the aggregate-result owner
bridge through both `vj run` and `vj build --emit exe`. The gate passed for
`tests/misc/testTaskLifecycleParity.vj` and
`tests/misc/testTaskOwnerBridge.vj`, covering scalar, captured-closure, array,
and object results on VM and native execution.

Progress for 008.2: `tests/misc/testTaskFailurePropagation.vj` and
`scripts/checks/workflow/check_vj_task_failure_matrix.sh` now verify that the original thrown
VJ string crosses the task future boundary unchanged, the task reaches
`failed`, and a repeated zero-timeout wait rethrows the same payload. The
dedicated VM/native failure gate passed.

Progress for 008.3: `tests/misc/testTaskCancellationTimeout.vj` and
`scripts/checks/workflow/check_vj_task_cancellation_timeout_matrix.sh` now verify that a
zero-timeout wait remains pending, a later wait still completes successfully,
and cancellation wins before owner execution without being overwritten by a
subsequent pump. The dedicated VM/native cancellation gate passed.

Progress for 008.4: `tests/misc/testTaskNestedRepeated.vj` and
`scripts/checks/workflow/check_vj_task_nested_repeated_matrix.sh` now verify nested owner-task
execution and repeatable parent results on VM and native paths. The new
`std.task.close` API is implemented on both VM and native paths;
`tests/misc/testTaskCloseAbandoned.vj` and
`scripts/checks/workflow/check_vj_task_close_matrix.sh` verify closing pending and completed
handles, idempotent close, and post-close invalidation on both paths.

Progress for 008.5: `tests/misc/taskCrossModuleHelper.vj` exports a task
function and a closure factory, while
`tests/misc/testTaskCrossModuleClosure.vj` verifies imported task execution and
capture retention through the imported closure on both VM and native paths.
The dedicated cross-module VM/native gate passed.

Progress for 008.6: `scripts/checks/workflow/check_vj_task_vm_native_parity.sh` now provides one
machine-checked parity entry point covering scalar and aggregate success,
failure propagation, cancellation and timeout observation, nested execution,
explicit close, repeated waits, and cross-module closure capture. All seven
fixtures passed through both `vj run` and `vj build --emit exe` native
execution.

Progress for 008.7: the native runtime tests verify deterministic cleanup of
abandoned pending tasks, completed and rejected task records, closure
environments, task registry handles, and aggregate-result roots. The new
`scripts/checks/workflow/check_vj_task_shutdown_leak.sh` runs the 330-case native runtime gate
and the complete VM/native task parity gate; both passed with zero failures.

Progress for 009.1: `tests/misc/testServerProductFixture.vj` is a durable
server-shaped regression fixture. It admits multiple request handlers before
waiting, performs database work, preserves a 404 response, converts a task
failure to a 500 response, observes a timeout without terminalizing the task,
and closes all request handles and the database during graceful shutdown.
`scripts/checks/language/check_vj_server_product_fixture.sh` passed through both VM and native
execution.

Progress for 009.2: `tests/misc/testGameProductFixture.vj` models a fixed frame
loop with a background aggregate resource load, cancellation of an unused load,
and deterministic state updates after the resource becomes ready. The fixture
also verifies repeated resource observation and explicit shutdown of both task
handles. Its VM/native gate passed; the fixture uses a typed aggregate cast at
the task boundary so native execution observes the same integer elements as VM.

Progress for 009.3: `tests/misc/testToolProductFixture.vj` admits parallel file
scan tasks, aggregates successful progress and one preserved failure payload,
and derives a deterministic failure exit code before closing all task handles.
`scripts/checks/language/check_vj_tool_product_fixture.sh` passed through both VM and native
execution.

Progress for 009.4: `scripts/checks/language/check_vj_product_fixtures_vm_native.sh` runs the
server, game, and tool fixture gates as one regression entry point. All three
passed through `vj run` and native executables.

Progress for 009.5: on the current macOS ARM64 development host, one measured
run of the dedicated gates took approximately 0.87s for server, 0.99s for
game, and 0.69s for tool (`/usr/bin/time -p`). These are local development
observations for regression-cost awareness only; they are not portability,
throughput, latency, or cross-platform performance claims.

Progress for 010.1: the Stage One acceptance audit confirmed the evidence for
001–009 from the current workspace. The foundation contract checker reports
16/16 baseline tasks, the grammar/type boundary gates pass, the task API
prototype lex/AST checks pass, and the focused parser, semantic, async, VM,
native-runtime, task-parity, and product-fixture commands all pass.

Progress for 010.2: the acceptance gate ran grammar inventory and editor
grammar checks, the type-composition and value/type-boundary checks, parser
`98/98`, semantic `22/22`, async `61/61`, VM `79/79`, native runtime `330/330`,
the aggregate task VM/native matrix, and the aggregate server/game/tool
VM/native product matrix.

Progress for 010.3: the public reference
[`docs/reference/vj-task-api.md`](../reference/vj-task-api.md) documents the
implemented `std.task` signatures and lifecycle, and the Concurrency section
of `docs/reference/language-reference.md` links to it.

Progress for 010.4: the public reference and language reference explicitly
defer `async`/`await`, channels, actors, implicit worker execution, and generic
`Task<T>` syntax. No deferred feature is presented as implemented.

Progress for 010.5: the independently reviewable acceptance record is
`docs/completed/vj-language-stage-one-acceptance-2026-07-29.md`, including
commands, observed results, public-reference links, and deferred scope.

Progress for 011.1: `docs/plan/vj-language-filesystem-path-audit-2026-07-29.md`
records the 24-function public `std.fs` surface, its 24 builtin contracts,
the VM/native owners, the broader but currently non-public C/C++ path library,
and the missing normalization, traversal, error, resource, platform, and
parity contracts. `scripts/checks/language/check_vj_filesystem_path_inventory.py` verifies the
inventory against the current source.

Progress for 011.2: `docs/plan/vj-language-path-semantics-2026-07-29.md`
defines lexical normalization separately from filesystem-aware
`resolveWithin(root, child)`. It records `.`/`..`, absolute and relative roots,
symlinks, component-aware containment, missing final components, POSIX and
Windows drive/UNC behavior, and distinct traversal/error outcomes.
`scripts/checks/language/check_vj_path_semantics_contract.py` verifies the required contract
distinctions.

Progress for 011.3.3: `docs/plan/vj-language-filesystem-error-ownership-contract-2026-07-29.md`
defines the canonical owned error record, stable filesystem error codes,
compatibility sentinel versus checked-exception transport, explicit handle
ownership, task capture, close behavior, and the GC safety boundary.
`scripts/checks/language/check_vj_filesystem_error_ownership_contract.py` verifies that the
record, error-code set, and ownership invariants remain present.

Progress for 011.4: `docs/plan/vj-language-filesystem-cleanup-platform-contract-2026-07-29.md`
freezes whole-file and explicit-handle cleanup order, task/thread and shutdown
ownership, POSIX/Windows close/rename/permission/temporary-directory behavior,
the process-wide current-directory boundary, and the deferred durability
scope. `scripts/checks/language/check_vj_filesystem_cleanup_platform_contract.py` verifies the
cross-platform matrix and lifecycle invariants.

Progress for 011.5.3: path inputs now have a stateless `std.path.validate`
diagnostic returning `ok`, `invalidPath`, or `tooLarge`. VM and native path
wrappers reject embedded-NUL and over-limit VJ strings at their own boundaries,
and `tests/misc/testPathModule.vj` verifies normal and 4096-byte-over-limit
inputs through both execution paths.

Progress for 011.5.4: `std.fs` now exposes `mkdirAll`, portable permission
read/write, `tempPath`, exclusive `tempFile`, and exclusive `tempDir`. VM and
native implementations share the same bounded input rules, use platform
exclusive creation primitives on POSIX, keep temporary resources caller-owned,
and return directory entries in deterministic lexicographic order. The fixture
`tests/misc/testFsResources.vj` passes through both `scripts/checks/language/check_vj_fs_resources_vm_native.sh`
paths. Windows permission mutation and temporary-resource creation remain
explicitly unsupported until their platform owner is implemented; no fallback
or copy/delete emulation is used.

Progress for 011.5.5: the bounded checked surface now includes read/write,
directory listing/creation/deletion, permission read/write, and temporary-file
and temporary-directory operations. Each failure creates an operation-local
filesystem error record and transports an owned object payload through
`VJ_EXCEPTION_IO_ERROR`; VM and native fixtures verify `domain`, `code`, and
`operation` on missing-path failures and verify successful checked operations.
The IR catch binder was corrected to preserve untyped original payloads rather
than forcing every catch variable to string, which is required for structured
errors and remains compatible with string throws.

Progress for 011.6.2: `tests/misc/testFsTraversalPlatformNegative.vj` and
`scripts/checks/language/check_vj_fs_traversal_platform_negative.sh` prove lexical traversal
distinctions (`normalize` root clamp, absolute-child `join` replacement,
component-aware `startsWith`, and parent-segment escapes that leave an apparent
root), platform-visible filesystem behavior (absolute temp/cwd paths, exact
byte I/O, deterministic `listDir` order, portable permissions), and negative
checked errors (`notFound`, `notEmpty`, and structured directory-read failure)
through both VM and native execution. Filesystem-aware `resolveWithin` remains
deferred and is not claimed by these fixtures.

Progress for 011.6.3: `tests/misc/testFsProductFixtures.vj` and
`scripts/checks/language/check_vj_fs_product_fixtures_vm_native.sh` exercise server upload
containment with lexical helpers, game asset directory loading, and tool scan
aggregation with a stable `notFound` checked failure through VM and native.

Progress for 011.6.4: `scripts/checks/language/check_vj_fs_path_parity_vm_native.sh` aggregates
the path module, resource, checked-error, traversal/platform/negative, and
server/game/tool product fixtures into one VM/native parity gate. That closes
`VJLANG-LT-011.6` without claiming deferred `resolveWithin` or explicit handle
APIs.

Progress for 012.1: `docs/plan/vj-language-process-handle-ownership-contract-2026-07-30.md`
defines an opaque `Process` handle, the
`new -> spawning -> running -> exiting -> closed` state machine, explicit
wait/close ownership with finalizer-only leak safety, argv-based spawn without
shell-string defaults, and the separation from raw pid/`HANDLE` values,
`std.env`, and `std.task`. `scripts/checks/language/check_vj_process_handle_ownership_contract.py`
verifies the contract. Stdio, exit status, timeout/signal, shell rejection, and
implementation remain later 012 owners.

Progress for 012.2: `docs/plan/vj-language-process-stdio-exit-contract-2026-07-30.md`
defines stdin/stdout/stderr modes (`inherit`, `pipe`, `null`, `capture`),
stream ownership tied to the process handle, binary byte transport, portable
exit-status fields (`kind`, `code`, `signal`, `success`), capture bounds, and
the absence of `lastProcessError`.
`scripts/checks/language/check_vj_process_stdio_exit_contract.py` verifies the contract.

Progress for 012.3: `docs/plan/vj-language-process-timeout-signal-env-contract-2026-07-30.md`
defines nonblocking and positive timeouts, kill-on-timeout as an explicit
option, task-cancel not killing children by default, portable terminate/kill/
interrupt mappings, environment inherit snapshots versus explicit overlays, and
stable timeout/unsupported codes.
`scripts/checks/language/check_vj_process_timeout_signal_env_contract.py` verifies the contract.

Progress for 012.4: `docs/plan/vj-language-process-shell-rejection-contract-2026-07-30.md`
rejects `system`/`popen`/auto-shell wrappers and space-splitting shims as public
defaults, requiring argv-only `spawn`/`run` shapes with fail-closed diagnostics.
`scripts/checks/language/check_vj_process_shell_rejection_contract.py` verifies the contract.

Progress for 012.5: `stdlib/std/process.vj` exposes argv-only
`spawn`/`run`/`waitFor`/`close`/`terminate`/`kill`/`isProcess`. The VM owner
adds `VJ_OBJ_PROCESS`; the native owner adds token-registry process handles and
tagged exit-status objects. Both use `posix_spawn` without shell defaults,
support nonblocking/positive timeouts plus terminate/kill, and return null on
spawn failure. Evidence:
`tests/misc/testProcessBasic.vj`,
`tests/misc/testProcessNegative.vj`,
`tests/misc/testProcessShellRejection.vj`, and
`scripts/checks/language/check_vj_process_matrix_vm_native.sh`.

Progress for 013.1: `docs/plan/vj-language-network-types-contract-2026-07-30.md`
defines opaque `SocketAddress`, `TcpListener`, `TcpConnection`, `UdpSocket`, and
`SocketFamily` types. It rejects raw descriptors and HTTP server ids as the
transport foundation, and keeps timeout/close, task integration, fixtures,
native verification, and the HTTP library boundary for later 013 owners.
`scripts/checks/language/check_vj_network_types_contract.py` verifies the contract.

Progress for 013.2: `docs/plan/vj-language-network-timeout-close-contract-2026-07-30.md`
defines portable `timeoutMs` rules, default task-cancel behavior that does not
auto-close sockets, TCP half-close versus full-close, and fail-closed timed-out
connect. Resource/task wiring, fixtures, native verification, and HTTP mapping
remain later 013 owners.
`scripts/checks/language/check_vj_network_timeout_close_contract.py` verifies the contract.

Progress for 013.3: `docs/plan/vj-language-network-resource-task-contract-2026-07-30.md`
defines defer-first ownership, typed `std.task` capture that does not invent
close, default cancel-without-auto-close, opt-in `closeOnCancel`, and abandoned
handle shutdown rules. Loopback fixtures, native verification, and HTTP mapping
remain later 013 owners.
`scripts/checks/language/check_vj_network_resource_task_contract.py` verifies the contract.

Progress for 013.4: `stdlib/std/socket.vj` exposes opaque TCP listen/accept/
connect/read/write/shutdownWrite/close and UDP bind/sendTo/recvFrom. The VM
owner uses `VJ_OBJ_SOCKET` with POSIX sockets, ephemeral loopback ports, and
fail-closed null results. Evidence:
`tests/misc/testSocketLoopback.vj`,
`tests/misc/testSocketFailure.vj`, and
`scripts/checks/language/check_vj_socket_loopback_failure_vm.sh`.

Progress for 013.5: Native ownership uses process-local `VjNativeSocketHandle`
tokens under `vj_native_socket_*` (avoiding the platform `vj_socket_*` C API),
LLVM contracts map `_socket_*` through that private namespace, and
`nativeLinkEntry.vj` materializes `std.socket`. Evidence:
`scripts/checks/language/check_vj_socket_loopback_failure_vm_native.sh` and
`scripts/checks/language/check_vj_socket_native_clean_env.sh`.

Progress for 013.6: `docs/plan/vj-language-network-http-library-boundary-2026-07-30.md`
fixes HTTP/`std.net`/Express as protocol/application layers above `std.socket`,
rejects silent id↔handle conversion, and keeps transport ownership local.
Evidence: `tests/misc/testSocketHttpBoundary.vj`,
`scripts/checks/language/check_vj_network_http_library_boundary.py`, and
`scripts/checks/language/check_vj_socket_http_boundary_vm_native.sh`.

Progress for 014.1: `docs/plan/vj-language-database-driver-inventory-2026-07-30.md`
records the current 18-function `std.db` surface, SQLite-only registration,
aspirational PostgreSQL/MySQL parse prefixes without drivers, and C/VM/native
pool evidence that is not yet a public ownership contract. Ownership, conversion,
migration, and cleanup remain `VJLANG-LT-014.2`–`014.5`.
`scripts/checks/language/check_vj_database_driver_inventory.py` verifies the inventory.

Progress for 014.2: `docs/plan/vj-language-database-ownership-contract-2026-07-30.md`
defines defer-first connection/result ownership, separates internal URL-keyed
pooling from future explicit `DbPool`, forbids implicit commit on close, and
fixes statement release at exec return vs `resultFree`. Conversion, migration,
and abandoned-resource fixtures remain later 014 owners.
`scripts/checks/language/check_vj_database_ownership_contract.py` verifies the contract.

Progress for 014.3: `docs/plan/vj-language-database-binding-conversion-contract-2026-07-30.md`
fixes positional `?` array binding, admitted null/string/int/float/bool
conversions, result lifetime across `next`/`resultFree`, and current
NULL→empty-string/`0` getter collapse. Migration and abandoned-resource
verification remain `VJLANG-LT-014.4`–`014.5`.
`scripts/checks/language/check_vj_database_binding_conversion_contract.py` verifies the contract.

Progress for 014.4: `docs/plan/vj-language-database-migration-recovery-contract-2026-07-30.md`
names `migrate`/`migrateTo`/`schemaVersion`/`vacuum`/`backup`, requires
versioned transactional apply with fail-closed rollback, and forbids
shell-out recovery. C `vj_db_sqlite_vacuum`/`backup` remain the baseline until
`std.db` exports land.
`scripts/checks/language/check_vj_database_migration_recovery_contract.py` verifies the contract.

Progress for 014.5: VM destroy releases abandoned connection+result slots
(`db_resources_close_at_vm_boundary`); native registers
`vj_native_db_cleanup` via `atexit`; product close/resultFree idempotence is
covered by `tests/misc/testDbCloseAbandoned.vj`. Evidence:
`scripts/checks/language/check_vj_db_close_abandoned_vm_native.sh` and
`scripts/checks/language/check_vj_database_abandoned_cleanup_contract.py`.

Progress for 015.1: `docs/plan/vj-language-serialization-config-boundary-2026-07-30.md`
separates JSON text (`std.json`), JSON wire (`JsonValue`), UTF-8 text/fs,
env-based config ingress, and the deferred binary/`std.config` gaps.
Conversion, schema, fixtures, and verification remain `VJLANG-LT-015.2`–
`015.5`. `scripts/checks/language/check_vj_serialization_config_boundary_contract.py`
verifies the contract.

Progress for 015.2: explicit `JsonValue as T` / nested-union narrowing is
allowed in `type_check_cast`; soft assign remains forbidden. Contract:
`docs/plan/vj-language-jsonvalue-static-conversion-contract-2026-07-30.md`.
Evidence: `tests/misc/testJsonValueExplicitAsCast.vj`,
`scripts/checks/language/check_vj_jsonvalue_static_conversion_vm_native.sh`,
`scripts/checks/language/check_vj_jsonvalue_static_conversion_contract.py`. Schema/defaults
and product config fixtures remain `VJLANG-LT-015.3`–`015.4`.

Progress for 015.3: `docs/plan/vj-language-serialization-schema-policy-2026-07-30.md`
locks open-object unknown keys, JSON-null/`JsonValueOrNull` nullability,
`*Default` helpers vs fail-soft getters, and product-owned required-field
errors (no JsonSchema engine). Evidence:
`tests/misc/testJsonSchemaFieldPolicy.vj`,
`scripts/checks/language/check_vj_serialization_schema_policy_vm_native.sh`,
`scripts/checks/language/check_vj_serialization_schema_policy_contract.py`. Product config
fixtures remain `VJLANG-LT-015.4`.

Progress for 015.4: `tests/misc/testProductConfigFixtures.vj` composes
`fs.readChecked` + `json.parseValue` + `env` override + `*Default` helpers for
server/game/tool lanes without `std.config`. Evidence:
`docs/plan/vj-language-product-config-fixtures-2026-07-30.md`,
`scripts/checks/language/check_vj_product_config_fixtures_vm_native.sh`,
`scripts/checks/language/check_vj_product_config_fixtures_contract.py`. Docs/diagnostics
closure remains `VJLANG-LT-015.5`.

Progress for 015.5: aggregate closure
`scripts/checks/language/check_vj_serialization_config_closure.sh` runs VM/native matrices,
soft-assign diagnostic text, `vjfmt --check` on `std.jsonValue` + LT-015
fixtures, and docs gates. Language reference lists `std.jsonValue` / `std.env`
and composed configuration. Evidence:
`docs/plan/vj-language-serialization-config-closure-2026-07-30.md`.

Progress for 016.1: `docs/plan/vj-language-logging-levels-fields-context-2026-07-30.md`
locks TRACE..FATAL/OFF against `VjLogLevel`, structured `fields`,
logger/scope contexts, and explicit error correlation (`correlationId`,
cause/domain/code). `std.log` remains unshipped; `println` is not structured
logging. Sinks/redaction remain `VJLANG-LT-016.2`–`016.3`.
`scripts/checks/language/check_vj_logging_levels_fields_context_contract.py` verifies the
contract.

Progress for 016.2: `docs/plan/vj-language-logging-sinks-ownership-2026-07-30.md`
locks console/file/rotating/callback/null sinks, single-logger handler
ownership, flush/free/shutdown + `defer` cleanup, and rejects network/shell
and `print`-as-sink. Redaction remains `VJLANG-LT-016.3`.
`scripts/checks/language/check_vj_logging_sinks_ownership_contract.py` verifies the contract.

Progress for 016.3: `docs/plan/vj-language-logging-redaction-secrets-2026-07-30.md`
locks a minimum case-insensitive leaf denylist (`password`, `token`,
`apiKey`, …), `[REDACTED]` replacement before sink write, and rejects message
auto-scan / memory-wipe / console-cleartext defaults. Product examples remain
`VJLANG-LT-016.4`.
`scripts/checks/language/check_vj_logging_redaction_secrets_contract.py` verifies the contract.

Progress for 016.4: `tests/misc/testProductLoggingExamples.vj` exercises
server/game/tool logger records with correlation + `[REDACTED]` fields via an
in-process callback-sink shape (`std.log` still unshipped). Evidence:
`docs/plan/vj-language-product-logging-examples-2026-07-30.md`,
`scripts/checks/language/check_vj_product_logging_examples_vm_native.sh`,
`scripts/checks/language/check_vj_product_logging_examples_contract.py`. Deterministic
test-output closure remains `VJLANG-LT-016.5`.

Progress for 016.5: deterministic golden lines
(`tests/misc/testLoggingDeterministicOutput.vj`) and cleartext-escape
diagnostics (`tests/misc/testLoggingFailureDiagnostics.vj`) pass VM/native.
Aggregate `scripts/checks/language/check_vj_logging_closure.sh` closes the LT-016 contract
wave. Evidence:
`docs/plan/vj-language-logging-deterministic-output-2026-07-30.md`.

Progress for 017.1: `docs/plan/vj-language-time-wall-monotonic-2026-07-30.md`
locks wall `now`/`nowMs` versus required public `monoNowNs` (C
`vj_time_nowNs` / `CLOCK_MONOTONIC` baseline) and rejects wall deltas for
elapsed timing. Timezone/random/id/tests remain `VJLANG-LT-017.2`–`017.5`.
`scripts/checks/language/check_vj_time_wall_monotonic_contract.py` verifies the contract.

Progress for 017.2: `docs/plan/vj-language-time-timezone-formatting-2026-07-30.md`
locks local `format`/`parse` versus UTC `formatUtc`/`parseUtc` over
strftime/strptime, empty-string/`-1` failures, and rejects IANA tzdb /
formatting monotonic ticks. Randomness remains `VJLANG-LT-017.3`.
`scripts/checks/language/check_vj_time_timezone_formatting_contract.py` verifies the contract.

Progress for 017.3: `docs/plan/vj-language-randomness-boundaries-2026-07-30.md`
locks seeded process-global PRNG (`vj_math_seed`/`rand`, required
`std.math` export) versus CSPRNG (`std.crypto.uuid`/`nanoid`, required
`randomBytes`), and forbids using `rand` for tokens. Identifiers remain
`VJLANG-LT-017.4`. `scripts/checks/language/check_vj_randomness_boundaries_contract.py`
verifies the contract.

Progress for 017.4: `docs/plan/vj-language-identifier-serialization-2026-07-30.md`
locks NanoID (21-char URL-safe default alphabet) and UUID v4 (36-char
lowercase hyphenated RFC 9562) string forms via modern-uuid. Platform
shape tests remain `VJLANG-LT-017.5`.
`scripts/checks/language/check_vj_identifier_serialization_contract.py` verifies the
contract.

Progress for 017.5: `scripts/checks/language/check_vj_time_random_id_platform.sh` runs
017.1–017.4 contract gates plus VM/native fixtures
`tests/misc/testTimeDeterministicPlatform.vj` (UTC golden/round-trip),
`tests/misc/testIdentifierShapeContract.vj` (NanoID/UUID shapes), and
`tests/stdlib/testFsTimeUtcContract.vj`. Unix hosts also exercise
`tests/bugs/testCppTime.vj`; Windows parse stays fail-closed debt.

Progress for 018.1: `docs/plan/vj-language-collections-iteration-audit-2026-07-30.md`
inventories arrays/tuples, typedMap*/typedSet*, string-handle
map/set/vec, and for-in (arrays/strings/tuples; not Map/Set handles).
Missing product ops remain `VJLANG-LT-018.2`.
`scripts/checks/language/check_vj_collections_iteration_audit.py` verifies the audit.

Progress for 018.2: `docs/plan/vj-language-collections-missing-ops-2026-07-30.md`
locks smallest gaps M1–M4 (null-vs-miss, getOr, Len naming, entries
for-in recipe) and rejects typedVec / Map for-in syntax / iterators.
Semantics/impl remain `VJLANG-LT-018.3`/`018.4`.
`scripts/checks/language/check_vj_collections_missing_ops.py` verifies the identification.

Progress for 018.3: `docs/plan/vj-language-collections-semantics-2026-07-30.md`
locks typed Map/Set mutation, order-independent equality, insertion
order, int|bool|string hashing, and explicit JSON pair/array shapes.
Implementation remains `VJLANG-LT-018.4`.
`scripts/checks/language/check_vj_collections_semantics_contract.py` verifies the contract.

Progress for 018.4: shared `std.collections` wrappers ship
`typedMapTryGet` (`[found,value]`), `typedMapGetOr`, `typedMapLen` /
`typedSetLen` on VM and native (same VJ source; no second native API).
Fixture `tests/misc/testTypedMapLookupContract.vj` covers null-vs-miss,
getOr, Len, and entries for-in. Gate:
`scripts/checks/language/check_vj_typed_collections_lookup_vm_native.sh`. Product/parity
expansion remains `VJLANG-LT-018.5`.

Progress for 018.5: `scripts/checks/language/check_vj_collections_product_parity_vm_native.sh`
runs 018.1–018.3 contract gates plus VM/native fixtures for lookup,
negative (unsupported keys, miss-vs-null, use-after-free),
server/game/tool workloads (`testTypedCollectionsProductWorkloads.vj`),
and `testTypedCollectionsVjValueContract.vj`.

Progress for 019.1: `docs/plan/vj-language-resource-handle-inventory-2026-07-30.md`
indexes fs (path-scoped, no public open handle), socket/process/task
opaque handles, db int handles + `resultFree`, and collection `*Free`.
Ownership helpers remain `VJLANG-LT-019.2`.
`scripts/checks/language/check_vj_resource_handle_inventory.py` verifies the inventory.

Progress for 019.2: `docs/plan/vj-language-resource-ownership-defer-2026-07-30.md`
locks defer-first acquire→release for opaque/`close`, integer/`*Free`,
and path-scoped fs (no defer close). GC/abandoned remain `VJLANG-LT-019.3`.
`scripts/checks/language/check_vj_resource_ownership_defer_contract.py` verifies the
contract.

Progress for 019.3: `docs/plan/vj-language-resource-gc-abandoned-cleanup-2026-07-30.md`
locks layered cleanup: defer product path, opaque GC finalizers as
leak-safety, integer abandoned sweeps at destroy, shutdown exactly-once
registries. Diagnostics remain `VJLANG-LT-019.4`.
`scripts/checks/language/check_vj_resource_gc_abandoned_cleanup_contract.py` verifies the
contract.

Progress for 019.4: `docs/plan/vj-language-resource-invalid-use-diagnostics-2026-07-30.md`
locks never-reopen, use-after-close fail-closed, and double-close as
idempotent or fail-closed per class (`invalidHandle`/`closed`). Verification
matrix remains `VJLANG-LT-019.5`.
`scripts/checks/language/check_vj_resource_invalid_use_diagnostics_contract.py` verifies the
contract.

Progress for 019.5: `docs/plan/vj-language-resource-verification-matrix-2026-07-30.md`
aggregates fs/socket/process/task/db/collections focused VM+native gates with
019.1–019.4 contracts. `scripts/checks/language/check_vj_resource_types_vm_native.sh` and
`scripts/checks/language/check_vj_resource_verification_matrix_contract.py` verify the lane.

Progress for 020.1: `docs/plan/vj-language-cli-argument-help-contract-2026-07-30.md`
locks `std.args` argv snapshot, declarative flags/options/positionals/`--`,
and `--help` stdout generation. Subcommands/env/exit remain `020.2`/`020.3`.
`scripts/checks/language/check_vj_cli_argument_help_contract.py` verifies the contract.

Progress for 020.2: `docs/plan/vj-language-cli-subcommand-env-config-contract-2026-07-30.md`
locks one-level subcommands and defaults < file < env < argv precedence
without `std.config` or CWD auto-load. Exit codes remain `020.3`.
`scripts/checks/language/check_vj_cli_subcommand_env_config_contract.py` verifies the
contract.

Progress for 020.3: `docs/plan/vj-language-cli-exit-code-contract-2026-07-30.md`
locks `std.process.exit`, codes `0`–`5` (success/usage/config/io/timeout),
and error-to-exit mapping. Completion/diagnostics remain `020.4`.
`scripts/checks/language/check_vj_cli_exit_code_contract.py` verifies the contract.

Progress for 020.4: `docs/plan/vj-language-cli-completion-diagnostics-contract-2026-07-30.md`
locks stderr `<program>: <kind>: <message>` diagnostics, secret redaction,
and bash/zsh completion derived from the same parser declarations. Fixture
remains `020.5`.
`scripts/checks/language/check_vj_cli_completion_diagnostics_contract.py` verifies the
contract.

Progress for 020.5: `docs/plan/vj-language-cli-compiler-tool-fixture-2026-07-30.md`
and `tests/misc/testCliCompilerToolFixture.vj` prove exit/diagnostic/
subcommand/config/completion conventions on VM+native (synthetic argv until
`std.args` ships).
`scripts/checks/language/check_vj_cli_compiler_tool_fixture_vm_native.sh` verifies the lane.

Progress for 021.1: `docs/plan/vj-language-stage-two-stdlib-contracts-2026-07-30.md`
aggregates 43 Stage Two (`011`–`020`) contract/inventory checkers.
`scripts/checks/stages/check_vj_stage_two_stdlib_contracts.py` passed 43/43. Product-user
verification remains `021.2`.

Progress for 021.2: `docs/plan/vj-language-stage-two-product-users-2026-07-30.md`
maps server/game/tool evidence for every `011`–`020` capability; gap-fill
`testStageTwoPromotedCapabilityUsers.vj` covers process/network/db/time/CLI.
`scripts/checks/stages/check_vj_stage_two_product_users_vm_native.sh` passed. Naming/parity
remain `021.3`.

Progress for 021.3: `docs/plan/vj-language-stage-two-tooling-parity-2026-07-30.md`
locks naming/editor/formatter/docs/parity; language-reference Core Modules
list Stage Two stdlib. `scripts/checks/stages/check_vj_stage_two_tooling_parity.sh` passed.
Coverage matrix remains `021.4`.

Progress for 021.4: `docs/plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md`
publishes covered `011`–`020` surfaces versus deferred `std.log`/`std.args`/
fs handles/extra DB drivers/async syntax. Change record remains `021.5`.
`scripts/checks/stages/check_vj_stage_two_coverage_deferred_matrix_contract.py` verifies.

Progress for 021.5: `docs/completed/vj-language-stage-two-acceptance-2026-07-30.md`
records Stage Two acceptance commands, observed results, docs links, and
deferred scope. `scripts/checks/stages/check_vj_stage_two_acceptance_record.py` verifies.

Progress for 022.1: `docs/plan/vj-language-product-perf-environment-2026-07-30.md`
locks host metadata, canonical server/game/tool inputs, `/usr/bin/time -p`
VM/native commands, and forbids portability/hard-real-time/QPS claims.
Benchmarks remain `022.2`–`022.4`.
`scripts/checks/language/check_vj_product_perf_environment_contract.py` verifies.

Progress for 022.2: `benchmarks/product/serverRequestConnectionDbBench.vj`
adds connection/database/request lanes; contract
`docs/plan/vj-language-server-product-benchmarks-2026-07-30.md`. Private
`sqlite::memory:` is unpooled (VM+native) so sequential connects stay empty;
`tests/misc/testDbMemoryConnectIsolation.vj` plus
`scripts/checks/language/check_vj_server_product_benchmarks_vm_native.sh` verify.

Progress for 022.3: `benchmarks/product/gameFrameResourceStateBench.vj`
adds frame/resource/state lanes; contract
`docs/plan/vj-language-game-product-benchmarks-2026-07-30.md`.
`scripts/checks/language/check_vj_game_product_benchmarks_vm_native.sh` verifies VM/native
markers and matching `GAME_BENCH_STATE` counts.

Progress for 022.4: `benchmarks/product/toolScanParseParallelBench.vj`
adds scan/parse-shaped/parallel lanes; contract
`docs/plan/vj-language-tool-product-benchmarks-2026-07-30.md`.
`scripts/checks/language/check_vj_tool_product_benchmarks_vm_native.sh` verifies.

Progress for 022.5: `docs/plan/vj-language-product-perf-results-2026-07-30.md`
records Darwin/arm64/M4 debug-host VM/native median `real` for server/game/
tool benches, cold vs warm native exec, and allowed variation until `026`.
`scripts/checks/language/check_vj_product_perf_results_contract.py` verifies.

Progress for 023.1: `docs/plan/vj-language-gc-observability-inventory-2026-07-30.md`
inventories active mark-sweep `GCStats` heap/alloc/pause fields, root and
finalizer gaps, GenGC-not-default, and absent `std.gc`.
`scripts/checks/language/check_vj_gc_observability_inventory.py` verifies.

Progress for 023.2: `docs/plan/vj-language-gc-diagnostic-vs-internal-2026-07-30.md`
classifies stable diagnostic snapshots versus internal collector/VM surfaces;
exposure remains `023.3`.
`scripts/checks/language/check_vj_gc_diagnostic_vs_internal_contract.py` verifies.

Progress for 023.3: `stdlib/std/gc.vj` exposes stable diagnostic metrics via
`_gc_metric` / `vj_gc_metric`; VM fills real heap/root/pause counters;
native API is present with zeroed object-heap fields.
`scripts/checks/language/check_vj_gc_diagnostics_vm_native.sh` verifies.

Progress for 023.4: `std.gc.exportReport()` emits schema
`vj.gc.diagnostic.v1` via `_gc_export_report` /
`vj_gc_diagnostics_format_json` for benchmarks and bug reports.
`scripts/checks/language/check_vj_gc_export_report_vm_native.sh` verifies.

Progress for 023.5: diagnostic reads are fail-soft (`-1` / `"{}"`), must not
start a GC cycle, and tolerate repeated snapshot/export under load.
`docs/plan/vj-language-gc-overhead-failure-2026-07-30.md` and
`scripts/checks/language/check_vj_gc_overhead_failure_vm_native.sh` verify.

Progress for 024.1: incremental budgets (`incremental_step_size`,
`incremental_time_budget_us`, enable switch) and manual collect
(`gc_collect` / `gc_maybe_collect` / `gc_finish_cycle`) are defined against
the active mark-sweep C API; public `std.gc` controls remain for `024.4`/`024.5`.
`scripts/checks/language/check_vj_gc_control_budgets_manual_contract.py` verifies;
`zig build test-gc` is 32/32.

Progress for 024.2: `max_heap_size` (0=unlimited) and fail-null `gc_alloc`
after one collect retry are defined; process RSS kill
(`vj_memory_set_limit`) is separated from GC OOM.
`scripts/checks/language/check_vj_gc_memory_limits_failure_contract.py` verifies.

Progress for 024.3: active mark-sweep has **no** background GC thread;
incremental is mutator-cooperative (`gc_step` / `gc_maybe_collect` on the
calling thread). GenGC `concurrent_marking` / `concurrent_workers` stay
deferred until GenGC is product-default.
`docs/plan/vj-language-gc-background-collection-2026-07-30.md` and
`scripts/checks/language/check_vj_gc_background_collection_contract.py` verify;
`zig build test-gc` is 32/32.

Progress for 024.4: server / game / tool matrix selects which GC controls are
appropriate (incremental soft pacing for server/game; default STW for tools;
heap ceiling OK; RSS kill host-only; background forbidden). Public `std.gc`
controls deferred to `024.5`; diagnostics remain the only shipped VJ surface.
`docs/plan/vj-language-gc-control-product-profiles-2026-07-30.md` and
`scripts/checks/language/check_vj_gc_control_product_profiles_contract.py` verify.

Progress for 024.5: each product-supported `gc.h` control maps to `test-gc`
regressions plus consolidated `test_gc_control_product_matrix`. Public
`std.gc` setters stay closed (VM/native object GC ≠ `GC*` control ABI; no
shim). `docs/plan/vj-language-gc-control-regression-2026-07-30.md` and
`scripts/checks/language/check_vj_gc_control_regression_contract.py` verify;
`zig build test-gc` is 33/33.

Progress for 025.1: closures/upvalues, typed-collection registries, module
constant caches, and native handle/closure registries are audited as
intentional, caller-owned, registry, or leak-risk retention. Tasks/futures
deferred to `025.2`.
`docs/plan/vj-language-long-lived-retention-audit-2026-07-30.md` and
`scripts/checks/language/check_vj_long_lived_retention_audit_contract.py` verify.

Progress for 025.2: task handles/futures, future-result roots, deferred
owner release, rejected-error payloads, and the absence of product VM
suspend-checkpoint roots are audited. Cancel ≠ close.
`docs/plan/vj-language-task-execution-retention-audit-2026-07-30.md` and
`scripts/checks/workflow/check_vj_task_execution_retention_audit_contract.py` verify.

Progress for 025.3: `tests/misc/testRetentionReleaseFixtures.vj` proves typed
Map/Set free fail-closed, map-id capturing closure (string key), and
task wait/close plus abandon/close on VM and native.
`scripts/checks/language/check_vj_retention_release_fixtures_vm_native.sh` passes. Native
`any`-param closure marshalling gap deferred to `025.5`.

Progress for 025.4: finalizers, pinning, write barriers, and roots are mapped
to `test-gc` plus consolidated `test_gc_finalizer_pin_barrier_roots`;
finalizers stay leak-safety only (`019.3`).
`docs/plan/vj-language-gc-finalizer-pin-barrier-roots-2026-07-30.md` and
`scripts/checks/language/check_vj_gc_finalizer_pin_barrier_roots_contract.py` verify;
`zig build test-gc` is 34/34.

Progress for 025.5: finite `OWN-001`…`OWN-006` register covers native `any`
closure marshalling, VM suspend roots, module-cache unload, unified `std.gc`
controls, raw-int task capture, and caller free/`close` discipline.
`docs/plan/vj-language-ownership-unresolved-tasks-2026-07-30.md` and
`scripts/checks/language/check_vj_ownership_unresolved_tasks_contract.py` verify.

Progress for 026.1: stable gate metrics are `vm_run_real_s` and
`native_run_real_s` (median of 3); cold native and build are recorded but not
default fail signals; GC pause/QPS excluded. Commands use `/usr/bin/time -p`
on the three `benchmarks/product/*` lanes.
`docs/plan/vj-language-perf-regression-metrics-2026-07-30.md` and
`scripts/checks/language/check_vj_perf_regression_metrics_contract.py` verify.

Progress for 026.2: product-lane baseline schema
`vj.perf.product.baseline.v1` lives at
`benchmarks/product/perf_baseline_v1.json` with comparison fields
(`deltaAbs`/`deltaPct`/`gateable`); seeded from `022.5` observations.
`docs/plan/vj-language-perf-baseline-storage-2026-07-30.md` and
`scripts/checks/language/check_vj_perf_baseline_storage_contract.py` verify.

Progress for 026.3: gateable metrics use warm band
`max(+100% baseline, +0.05s)` with a 0.05s startup floor; cold/build always
`observe`; env mismatch forces `observe`. Synthetic verdict cases pass in
`scripts/checks/language/check_vj_perf_variation_policy_contract.py`.
`docs/plan/vj-language-perf-variation-policy-2026-07-30.md` verifies.

Progress for 026.4: `scripts/checks/language/check_vj_perf_regression_gate.py` and
`make check-vj-product-perf-gate` run 026.1–026.3 (+026.5) contracts then
baseline self-compare; optional `--candidate` compare. Live re-measure is not
mandatory on every CI tick.
`docs/plan/vj-language-perf-regression-gate-integration-2026-07-30.md` verifies.

Progress for 026.5: green gate observations are fenced from portability,
hard-real-time, QPS/FPS, and release claims; report template requires a
`Non-claim` line. Cross-links `FOUNDATION-012`, `022.1`, `022.5`, and `027.3`.
`docs/plan/vj-language-perf-claim-wall-2026-07-30.md` and
`scripts/checks/language/check_vj_perf_claim_wall_contract.py` verify. Completes `VJLANG-LT-026`.

Progress for 027.1: Stage Three evidence aggregator re-ran 022–026 checkers,
VM/native GC/retention gates, and `zig build test-gc` (34/34) at 23/23.
`docs/plan/vj-language-stage-three-perf-gc-evidence-2026-07-30.md` and
`scripts/checks/stages/check_vj_stage_three_perf_gc_evidence.py` verify.

Progress for 027.2: public runtime observability reference published at
`docs/reference/vj-runtime-observability.md`; language-reference Core Modules
lists `std.gc`.
`scripts/checks/language/check_vj_runtime_observability_reference_contract.py` verifies.

Progress for 027.3: GC-default is mark-sweep; hard-real-time guarantees
refused; cross-links `FOUNDATION-012` / `026.5` / `027.2`.
`docs/plan/vj-language-gc-default-non-hard-realtime-boundary-2026-07-30.md` and
`scripts/checks/language/check_vj_gc_default_non_hard_realtime_boundary_contract.py` verify.

Progress for 027.4: server/game/tool product fixtures measured with
`/usr/bin/time -p` then correctness VM/native gate; Darwin/arm64/debug
observation recorded.
`docs/plan/vj-language-stage-three-product-fixtures-measured-2026-07-30.md` and
`scripts/checks/stages/check_vj_stage_three_product_fixtures_measured.sh` verify.

Progress for 027.5: Stage Three acceptance record published;
`docs/completed/vj-language-stage-three-acceptance-2026-07-30.md` and
`scripts/checks/stages/check_vj_stage_three_acceptance_record.py` verify.
Completes `VJLANG-LT-027` / Stage Three.

Progress for 028.1: Stage Four server fixture requirements lock config,
logging-shape, TCP, DB, task, and shutdown to shipped `std.*` (no
`std.log`/`std.config`/HTTP identity).
`docs/plan/vj-language-stage-four-server-fixture-requirements-2026-07-30.md`
and `scripts/checks/stages/check_vj_stage_four_server_fixture_requirements_contract.py`
verify.

Progress for 028.2: durable fixture `tests/misc/testStageFourServerProduct.vj`
implements the smallest complete server; VM/native gate passes.
`docs/plan/vj-language-stage-four-server-product-impl-2026-07-30.md` and
`scripts/checks/stages/check_vj_stage_four_server_product_vm_native.sh` verify.

Progress for 028.3: TCP handler throw → `ERR 500` without abort; accept
timeout observes `null` without leaking the listener; post-failure shutdown
still closes remaining task/listener/db handles.
`docs/plan/vj-language-stage-four-server-failure-injection-2026-07-30.md`
verifies via the same VM/native gate.

Progress for 028.4: VM/native correctness plus native clean-environment
execution (`env -i`, `PATH=/nonexistent`) for the Stage Four server fixture.
`docs/plan/vj-language-stage-four-server-vm-native-clean-env-2026-07-30.md` and
`scripts/checks/stages/check_vj_stage_four_server_clean_env.sh` verify.

Progress for 028.5: fixture preserved as long-term regression via
`make check-vj-stage-four-server` and
`scripts/checks/stages/check_vj_stage_four_server_regression_contract.py`.
Completes `VJLANG-LT-028`.

Progress for 029.1: observable outputs and non-HTTP protocol fixtures locked
(`OK 201` / `ERR 500` / task / log / shutdown).
`docs/plan/vj-language-stage-four-server-observables-2026-07-30.md` and
`scripts/checks/stages/check_vj_stage_four_server_observables_contract.py` verify.

Progress for 029.2: VM/native exit codes and `STAGE4_SERVER` observable line
compare identical.
`docs/plan/vj-language-stage-four-server-vm-native-compare-2026-07-30.md` and
`scripts/checks/stages/check_vj_stage_four_server_vm_native_compare.sh` verify.

Progress for 029.3: named-export `stageFourServerRoutes.vj`, resource
use-after-close/wrong-kind cases, and attached `test-package`/`test-ffi`
(fixed `test-ffi` link of `path_lexical.cpp`).
`docs/plan/vj-language-stage-four-server-module-package-ffi-resource-2026-07-30.md`
and `scripts/checks/stages/check_vj_stage_four_server_module_package_ffi_resource.sh` verify.

Progress for 029.4: repeatable acceptance command set published;
`scripts/checks/stages/check_vj_stage_four_server_acceptance.sh` aggregates them.
Completes `VJLANG-LT-029`.

Progress for 030.1–030.4: `tests/misc/testStageFourServerConcurrencyGc.vj`
covers concurrent requests/cancel, DB/socket cleanup, GC observation, and
process restart handoff + partial failure; VM/native observable
`STAGE4_SERVER_030` matches.
`docs/plan/vj-language-stage-four-server-concurrency-gc-2026-07-30.md` and
`scripts/checks/stages/check_vj_stage_four_server_concurrency_gc_vm_native.sh` verify.

Progress for 030.5: limits/non-claims recorded (no hard-RT/QPS/HA overclaim).
`docs/plan/vj-language-stage-four-server-concurrency-gc-limits-2026-07-30.md`
and `scripts/checks/stages/check_vj_stage_four_server_concurrency_gc_limits_contract.py`
verify. Completes `VJLANG-LT-030`.

Progress for 031.1–031.5: Stage Four headless game fixture requirements,
deterministic 3-frame loop with synthetic input, background load/cancel,
state/cleanup verify, and `make check-vj-stage-four-game` regression gate.
`tests/misc/testStageFourGameProduct.vj` prints
`STAGE4_GAME frames=3 score=18 cancelled=1 resourceReady=1 exit=0`.
Completes `VJLANG-LT-031`.

Progress for 032.1–032.5: game runtime boundaries fixture observes
frame/alloc + `std.gc` diagnostics, background task shutdown, VM/native host
surface, and non-guarantees (no FPS/hard-RT/graphics ABI).
`make check-vj-stage-four-game-runtime` verifies. Completes `VJLANG-LT-032`.

Progress for 033.1–033.5: graphics/audio/input host contracts inventoried with
ownership/VM-native/syntax exclusion; finite deferred record `HOST-001`…`005`
instead of a fake backend fixture. Headless `031`/`032` remain executable proof.
`make check-vj-stage-four-game-host` verifies. Completes `VJLANG-LT-033`.

Progress for 034.1–034.5: Stage Four compiler/automation tool fixture
requirements, typed diagnostics, cancel/progress/logging/exit, large-input and
missing-file failure, and long-term regression preservation.
Observable `STAGE4_TOOL completed=3 failed=1 cancelled=1 diags=1 exit=1`.
`make check-vj-stage-four-tool` verifies. Completes `VJLANG-LT-034`.

Progress for 035.1–035.4: Stage Four tool CLI/failure contract locks commands,
exit codes `0..5`, malformed/missing/permission/partial failure matrix, and
actionable diagnostics. Observable
`STAGE4_TOOL_CLI usage=ok config=ok partial=1/2 diags=3 exit=1`.
`make check-vj-stage-four-tool-cli` verifies. Completes `VJLANG-LT-035`.

Progress for 036.1–036.4: tool VM/native compare, cross-module scan helper,
package/FFI suites, clean-env native execution, and parity matrix row.
Relocation remains optional without `VJ_RELEASE_STAGE_ROOT`.
`make check-vj-stage-four-tool-acceptance` verifies. Completes `VJLANG-LT-036`.

Progress for 037.1–037.5: Stage Four acceptance aggregates server/game/tool
clean-workspace and VM/native gates, confirms durable regression identities,
records product-testing root causes, and publishes
`docs/completed/vj-language-stage-four-acceptance-2026-07-30.md`.
`make check-vj-stage-four-acceptance` verifies. Completes `VJLANG-LT-037`.

Progress for 038.1–038.4: Stage Five CLI inventory locks `vj` subcommands by
role, stable exit/output contracts, public vs development-only separation, and
executable smoke (`--help` inventory, unknown-command failure, run/build).
`make check-vj-stage-five-cli-inventory` verifies. Completes `VJLANG-LT-038`.

Progress for 039.1–039.5: Stage Five clean-install defines candidate targets,
builds host `install-vj-release`, archives/extracts/relocates, proves
version/help + three Stage Four products under `PATH=/nonexistent`, and records
non-host targets as unavailable/unverified.
`make check-vj-stage-five-clean-install` verifies. Completes `VJLANG-LT-039`.

Progress for 040.1–040.5: Stage Five minimum package ecosystem freezes
identity/manifest/lock, local/file offline lanes, fail-closed recovery, and
explicit future scope for public registry/auth; `zig build test-package` plus
clean-env `vjpm` smoke verify.
`make check-vj-stage-five-package-ecosystem` verifies. Completes `VJLANG-LT-040`.

Progress for 041.1–041.5: Stage Five product docs publish language introduction /
gradual typing, server-game-tool tutorials, runtime boundaries, camelCase
snippet audit, and a documentation claim wall.
`make check-vj-stage-five-product-docs` verifies. Completes `VJLANG-LT-041`.

Progress for 042.1–042.5: Stage Five language change proposal process locks
product problem + fixture, library/API alternative analysis, cross-cutting
impact, required tests, and connection to the foundation change gate; template
published.
`make check-vj-stage-five-change-proposal-process` verifies. Completes
`VJLANG-LT-042`.

Progress for 043.1–043.5: compatibility/migration policy locks SemVer
boundaries, deprecation windows, formatter limits, alias rejection, and a
camelCase compatibility fixture.
`make check-vj-stage-five-compatibility-migration` verifies. Completes
`VJLANG-LT-043`.

Progress for 044.1–044.5: continuous quality gate bundle aggregates foundation,
product, perf/observability, and clean-install lanes and fails closed.
`make check-vj-stage-five-quality-gates` verifies. Completes `VJLANG-LT-044`.

Progress for 045.1–045.5: Stage Five acceptance record published; aggregate
acceptance gate green; next bounded scope is proposal-gated only.
`make check-vj-stage-five-acceptance` verifies. Completes `VJLANG-LT-045`.

Progress for 011.3.2: `docs/plan/vj-language-filesystem-api-contract-2026-07-29.md`
defines the bounded file, directory, portable-permission, and temporary-resource
surface. It fixes exact byte and ordering behavior, rejects shell and
copy/delete fallbacks, requires exclusive temporary creation, and records the
deferred structured-error and explicit-resource ownership boundary.
`scripts/checks/language/check_vj_filesystem_api_contract.py` verifies the contract, together
with the refreshed filesystem inventory gate.

Progress for 007.1.1: the native ABI now reserves a process-local `uint64_t`
token handle with zero as the invalid value, stable pending/running/ready/
rejected/cancelled/timeout state values, and an owned callable plus copied
argument-snapshot submission boundary. Native task values do not reuse VM
object pointers. The ABI contract test passes as part of
`zig build test-native-runtime-strings`; the native task path is now complete
through 007.1.4.

Progress for 007.1.2: native lowering now declares and resolves the task
creation, owner-thread query, and queue-pump symbols. The native-link archive
includes the shared async, atomic, and lock-free runtime dependencies, and the
native stdlib bundle materializes `std.task`. `tests/misc/testTaskOwnerBridge.vj`
compiles through the real LLVM/native linker and its executable passes, while
`zig build test-native-runtime-strings` passes 324/324 with direct owner,
spawn, and pump coverage.

Progress for 007.1.3: native `isTask`, `state`, `isReady`, `waitFor`, `cancel`,
and `isCancelled` now operate on the same token registry and future state
machine. Zero-timeout waits remain nonblocking, cancellation is a single-winner
transition, and every terminal future reports ready to match the VM contract.
The native runtime suite passes 325/325, and the complete
`tests/misc/testTaskOwnerBridge.vj` source compiles, links, and runs on the
native path.

Progress for 007.1.4: native admission now registers runtime cleanup, retains
the submitted closure handle, keeps its future/promise alive through owner
execution, and releases task records and callable references during runtime
cleanup. The native VJ smoke covers a captured closure (`seed -> 42`), while
the native runtime suite verifies task-handle cleanup; VM and native execution
both pass the task smoke. `zig build test-native-runtime-strings` passes
326/326.

Progress for 007.2.1: native task future creation now captures the native async
ownership hooks before admission. Scalar, string, array, and object results
are verified through the VM and native `testTaskOwnerBridge.vj` smoke. Native
aggregate results retain an async root until the task record is released, and
cleanup now releases task futures before evaluating remaining root barriers.
The native runtime suite passes 327/327, and the native executable compiles,
links, and runs successfully.

Progress for 007.2.2: native task pumping now installs the existing native
exception boundary around callable execution. A thrown VJ value is preserved
as a retained async error payload, the future transitions to rejected instead
of resolving with zero, and `waitFor` rethrows the original exception payload
through the normal native catch path. `tests/misc/testTaskOwnerBridge.vj`
verifies the same original string error on VM and native execution; the native
runtime suite passes 327/327, and the native executable passes. A separate
state-observation timing issue after VM rejection remains intentionally
scoped to 007.2.3 rather than being hidden in this error-payload task.

Progress for 007.2.3.1: native task reads now repeat rejected waits through
the same retained exception payload, while invalid task tokens return
`invalid`, not-ready, zero-wait, and false cancellation results without
dereferencing arbitrary memory. The native runtime suite passes 328/328.
The VM/native VJ smoke still passes.

Progress for 007.2.3.2: VM task execution now isolates the task's exception
stack, defer stack, current exception, and diagnostic-suppression context from
the owner call's active control-flow scope. A thrown task value therefore
rejects the future instead of entering the owner's catch or leaving the future
`running`; `waitFor` returns immediately after rethrowing the original value.
The VM smoke verifies terminal `failed` state and repeated zero-timeout
rejection reads, while the native executable verifies the same source-level
error behavior. `zig build test-vm` passes 79/79 and
`zig build test-native-runtime-strings` passes 328/328.

Progress for 007.3.1: both task paths enforce cancellation as a single-winner
transition before owner execution. A cancelled task is terminal and ready,
owner pumping drains its queue entry without invoking the callable, and later
completion cannot overwrite `cancelled`. The VM suite's cancellation and race
rows, native runtime cancellation coverage, and the VM/native task smoke all
pass (`79/79`, `328/328`, and both source-level smoke runs).

Progress for 007.3.2: VM and native timeout observations leave the underlying
task pending and not-ready, do not invoke the callable on the waiting thread,
and still allow later owner-thread completion. The VM timeout regression and
the native non-owner timeout-then-owner-completion regression both pass;
`zig build test-vm` passes 79/79 and
`zig build test-native-runtime-strings` passes 329/329.

Progress for 007.3.3: VM shutdown cancels pending task work and releases the
task runtime after externally held futures are safe to release; abandoned task
handles do not invoke their callable. Native runtime shutdown now has a
dedicated pending-closure fixture proving that task tokens and retained
closure environments are released without owner pumping. `zig build test-vm`
passes 79/79 and `zig build test-native-runtime-strings` passes 330/330.

Progress for 007.3.4.1: `tests/misc/testTaskLifecycleParity.vj` now exercises
the same pending, zero-timeout, successful owner completion, cancellation,
and post-pump observations on the VM and native paths. The source-level
matrix is compiled and run in both modes; positive-timeout and shutdown rows
remain explicitly scoped to 007.3.4.2 because their evidence must be bounded
at the runtime/test harness layer rather than depend on scheduler timing.

Progress for 007.3.4.2: bounded positive-timeout and shutdown evidence now
comes from the VM `timeout_then_owner_completion` and `shutdown_cancels_pending`
rows plus native non-owner timeout and abandoned-pending-closure fixtures.
Together with the deterministic source-level matrix, these rows cover
cancellation, non-terminal timeout, later owner completion, shutdown, and
ownership release without scheduler-dependent assertions. The VM suite passes
79/79 and the native runtime suite passes 330/330.

Progress for 007.4.1–007.4.3: native owner-queue execution now has an
explicit regression proving that a non-owner worker cannot pump or invoke
work, while the VM executor race matrix continues to prove one terminal
winner across repeated cancellation/owner races. The native runtime suite
passes 330/330 and the VM suite passes 79/79. The public `std.task` contract
now explicitly records owner-only execution; a true multi-worker scheduler is
not claimed by this API.

Progress for 007.5.1: the current validation host is `Darwin arm64`. The
default `zig build` succeeds, native task runtime coverage passes 330/330, and
`tests/misc/testTaskLifecycleParity.vj` compiles and runs through the real
native executable path. `make check-release-target-verification` classifies
`release-macos-aarch64` as native-host-verified, `release-macos-x86_64` as
same-SDK-family cross-built, and both Linux targets as requiring external
SDK/toolchains. These classes are evidence boundaries, not a claim that every
cross-built artifact has runtime support on the current host.

Progress for 007.5.2: `make check-release-supported-build-matrix` passes and
locks the four declared Linux/macOS release wrappers to the canonical build
driver. The real `aarch64-macos.11.0.0` release build succeeds on this host.
The real `x86_64-macos.10.15.0`, `x86_64-linux-gnu`, and `aarch64-linux-gnu`
release commands all stop before artifact production because no target-
compatible LLVM toolchain is configured on the current Darwin arm64 host.
This closes matrix verification while leaving those three target outcomes as
packaging/runtime evidence gaps for 007.5.3; cross-build failure is not
converted into a support claim.

Progress for 007.5.3: target availability is now recorded against the current
`Darwin arm64` validation host:

| Target | Current evidence class | Boundary and promotion condition |
|---|---|---|
| `macos-aarch64` | first-class/native-host-verified | Release build and native task smoke pass on the matching host. |
| `macos-x86_64` | best-effort/deferred runtime proof | Same-SDK-family cross-build is not native runtime proof; requires a matching Intel Mac or an equivalent target-native acceptance lane. The current host rejects the release because its LLVM installation has no target-compatible x86_64 configuration. |
| `linux-x86_64` | unsupported on this host / external-toolchain required | Requires a target-family Linux SDK/toolchain or matching Linux host before packaging and runtime evidence can be claimed. The current host rejects the release before artifact production because target-compatible LLVM is unavailable. |
| `linux-aarch64` | target-native verified in external Linux ARM64 lane; not verified on current Darwin host | The matching Linux ARM64 release container produced the staged bundle and ran the native task smoke. The current Darwin host still does not claim Linux runtime support. |
| `windows-x86_64` | implementation coverage only | Not part of the current four-target GA release matrix; no native task support claim or release acceptance is made here. |

These are evidence classifications, not permanent language limitations. A
target can be promoted only after its matching host/toolchain produces the
artifact and runs the task lifecycle smoke without simulation or host-family
substitution.

Progress for 007.5.4.1: the installed `zig-out/macos-aarch64/bin/vj` release
artifact reports `vjlanguage v0.2.0-beta.3`, and its `build --emit exe` path
compiled `tests/misc/testTaskLifecycleParity.vj` into a native executable that
ran successfully. The earlier `vj run` check is retained only as VM evidence;
the release-artifact native build is the evidence used for this subtask.

Progress for 007.5.4.2.1: the current Darwin arm64 host was run against the
real release wrappers for `x86_64-macos.10.15.0`, `x86_64-linux-gnu`, and
`aarch64-linux-gnu`. Each stopped before artifact production with the explicit
`no target-compatible LLVM toolchain configured` failure. The result is
recorded as fail-closed/unavailable, not as packaging success and not as
runtime evidence. `make check-release-support-tiers` and
`make check-release-platform-matrix` both pass with the same boundary.

Progress for 007.5.4.2.2: the repository Docker Compose Linux ARM64 target
lane supplied LLVM/LLD 18 and target-matched vendor inputs. The first build
exposed a real portability defect in `src/runtime/atomics.cpp`: fixed-width
32-bit VJ atomics were incorrectly passed through `atomic_*_fast32_t`, whose
ARM64 parameter type is 64-bit. The implementation now uses the corresponding
`atomic_*_least32_t` type, preserving the VJ 32-bit ABI and compiling on both
the host and Linux ARM64. The corrected container build passed
`install-vj-release` and bundled-LLD staging; the staged bundle passed CLI
module-boundary, linker-dedup, dependency-closure, and GLIBC 2.35 baseline
checks. This was initially packaging-only evidence for `linux-aarch64`; the
later matching Linux ARM64 lane also supplied target-native runtime evidence,
without inferring any Darwin-host runtime claim.

Progress for 007.5.4.3: deferred-target promotion now has one explicit
evidence contract. The target wrapper and dependency closure must pass first;
then the target artifact must compile and run the task lifecycle parity source;
finally, a matching OS/architecture host must run the shipped smoke and record
runtime evidence. Packaging-only success, emulation, simulation, or a public
GA matrix row cannot promote a target to first-class support.

Current 007.5.4 native-smoke boundary: the Linux ARM64 package still passes
release staging, bundled-LLD staging, dependency closure, and the GLIBC 2.35
baseline. The first target smoke exposed two root portability defects:
fixed-width ARM64 atomics were using the wrong fast-width type, and
artifact-local linker inputs were losing to repository-root host objects. The
resulting runtime smoke then exposed two task ABI defects: raw
main-executable function pointers were misclassified as tagged integers, and
typed/captured task results were not re-boxed as VJ `any` values. The runtime
now validates executable mappings, resolves captured closure environments
before result boxing, and ELF native executables export the generated dispatch
metadata used by the runtime. A freshly staged Linux ARM64 bundle now
compiles and runs both `tests/misc/testTaskOwnerBridge.vj` and
`tests/misc/testTaskLifecycleParity.vj`, including captured closures,
aggregate results, failure propagation, cancellation, and repeatable waits.
This is target-native evidence for Linux ARM64. Together with the macOS ARM64
smoke and the explicit fail-closed/packaging-only records for unavailable x86
targets, this closes 007.5.4 without promoting unavailable targets.

### VJLANG-LT-008 — Establish the task lifecycle test matrix

Ordered subtasks:

- [x] **008.1 Add success and result tests.**
  - [x] **008.1.1 Verify scalar success and repeatable results.**
  - [x] **008.1.2 Verify aggregate result preservation.**
  - [x] **008.1.3 Run the dedicated VM/native success-result gate.**
- [x] **008.2 Add failure and error propagation tests.**
  - [x] **008.2.1 Verify original thrown values cross the task boundary.**
  - [x] **008.2.2 Verify failed state and repeatable rejection.**
  - [x] **008.2.3 Run the dedicated VM/native failure gate.**
- [x] **008.3 Add cancellation and timeout tests.**
  - [x] **008.3.1 Verify zero-timeout observation is non-terminal.**
  - [x] **008.3.2 Verify cancellation wins before owner execution.**
  - [x] **008.3.3 Run the dedicated VM/native cancellation gate.**
- [x] **008.4 Add nested, repeated-wait, and abandoned-handle tests.**
  - [x] **008.4.1 Verify owner-thread nested task execution.**
  - [x] **008.4.2 Verify repeated results.**
  - [x] **008.4.3 Run the dedicated VM/native nested-task gate.**
  - [x] **008.4.4 Add explicit close/abandoned-handle lifecycle coverage.**
- [x] **008.5 Add cross-module and closure-capture tests.**
  - [x] **008.5.1 Verify imported task functions.**
  - [x] **008.5.2 Verify closures created by imported code retain captures.**
  - [x] **008.5.3 Run the dedicated VM/native cross-module gate.**
- [x] **008.6 Add VM/native parity rows.**
  - [x] **008.6.1 Define the complete task lifecycle parity fixture set.**
  - [x] **008.6.2 Run every fixture through VM and native execution.**
  - [x] **008.6.3 Preserve one aggregate machine-checked parity gate.**
- [x] **008.7 Add deterministic shutdown and leak checks.**
  - [x] **008.7.1 Verify abandoned, completed, rejected, and cancelled task cleanup.**
  - [x] **008.7.2 Verify closure and aggregate-result ownership is released.**
  - [x] **008.7.3 Run the native shutdown/leak and VM/native parity gate.**

Acceptance: the matrix is machine-checked and failures identify the owning
language/runtime layer.

### VJLANG-LT-009 — Build three concurrent product fixtures

Ordered subtasks:

- [x] **009.1 Server fixture.** Concurrent requests, timeout, database work,
  error response, and graceful shutdown.
  - [x] **009.1.1 Admit multiple request handlers before waiting.**
  - [x] **009.1.2 Cover database success, not-found, error, and timeout paths.**
  - [x] **009.1.3 Close request and database resources during shutdown.**
  - [x] **009.1.4 Run the server fixture on VM and native.**
- [x] **009.2 Game fixture.** Frame loop, background resource load, cancellation,
  and deterministic state update.
  - [x] **009.2.1 Run a fixed frame loop around a background load.**
  - [x] **009.2.2 Cancel an unused load before owner execution.**
  - [x] **009.2.3 Verify deterministic state and repeated resource access.**
  - [x] **009.2.4 Run the game fixture on VM and native.**
- [x] **009.3 Tool fixture.** Parallel file scan, failure aggregation, progress,
  and exit-code behavior.
  - [x] **009.3.1 Admit parallel file scan tasks.**
  - [x] **009.3.2 Aggregate successful progress and a failed scan.**
  - [x] **009.3.3 Verify the deterministic failure exit code.**
  - [x] **009.3.4 Run the tool fixture on VM and native.**
- [x] **009.4 Run every fixture on VM and native.**
  - [x] **009.4.1 Preserve separate server, game, and tool gates.**
  - [x] **009.4.2 Preserve one aggregate product-fixture gate.**
- [x] **009.5 Record performance observations without claiming portability.**
  - [x] **009.5.1 Measure each fixture with an explicit host-local command.**
  - [x] **009.5.2 Record wall/user/system observations.**
  - [x] **009.5.3 Keep the observations separate from portability claims.**

Acceptance: all three fixtures are durable regression programs, not one-off
demos.

### VJLANG-LT-010 — Stage One acceptance

Ordered subtasks:

- [x] **010.1 Confirm 001–009 evidence.**
  - [x] **010.1.1 Confirm baseline contract and complexity evidence.**
  - [x] **010.1.2 Confirm task prototype, lifecycle, and product evidence.**
  - [x] **010.1.3 Confirm every recorded command against the current workspace.**
- [x] **010.2 Run grammar, type, VM/native, runtime, and product gates.**
  - [x] **010.2.1 Run grammar inventory and editor grammar gates.**
  - [x] **010.2.2 Run type, parser, and semantic gates.**
  - [x] **010.2.3 Run async, VM, native runtime, task parity, and product gates.**
- [x] **010.3 Publish the public task API reference.**
  - [x] **010.3.1 Document the implemented `std.task` signatures.**
  - [x] **010.3.2 Document lifecycle, timeout, failure, cancellation, and close.**
  - [x] **010.3.3 Link the reference from the language reference.**
- [x] **010.4 Record deferred channels, actors, and async syntax explicitly.**
  - [x] **010.4.1 Keep `async`/`await` outside the current language surface.**
  - [x] **010.4.2 Keep channels, actors, and implicit workers deferred.**
  - [x] **010.4.3 Keep generic `Task<T>` syntax deferred.**
- [x] **010.5 Create an independently reviewable change record.**
  - [x] **010.5.1 Record commands and observed results.**
  - [x] **010.5.2 Record the public reference and deferred scope.**

Acceptance: Stage One is closed only when the public task model is stable and
all three product fixtures pass.

## 5. Stage Two — Public standard-library productization

**Stage exit goal:** VJ has a coherent standard library for real products,
without duplicating language concepts for each domain.

### VJLANG-LT-011 — File system and path library

Ordered subtasks:

- [x] **011.1 Inventory current file/path APIs and gaps.**
  - [x] **011.1.1 Inventory the public `std.fs` surface and builtin owners.**
  - [x] **011.1.2 Inventory the lower-level C/C++ path capability.**
  - [x] **011.1.3 Record missing semantics, resource APIs, and parity evidence.**
  - [x] **011.1.4 Add a machine-checked inventory gate.**
- [x] **011.2 Define path normalization and traversal semantics.**
  - [x] **011.2.1 Separate lexical normalization from filesystem resolution.**
  - [x] **011.2.2 Define `.`/`..`, roots, separators, symlinks, and containment.**
  - [x] **011.2.3 Define POSIX/Windows and distinct traversal-error behavior.**
  - [x] **011.2.4 Add a machine-checked semantics contract gate.**
- [x] **011.3 Define read, write, directory, permission, and temporary-file APIs.**
  - [x] **011.3.1 Define the separate lexical `std.path` public surface.**
- [x] **011.3.2 Define file, directory, permission, and temporary-resource contracts.**
- [x] **011.3.3 Define structured errors and ownership for filesystem operations.**
- [x] **011.4 Define resource cleanup and platform differences.**
  - [x] **011.4.1 Define whole-file and explicit-handle close ordering.**
  - [x] **011.4.2 Define POSIX/Windows path, rename, permission, and temporary-resource mapping.**
  - [x] **011.4.3 Define task/thread/shutdown ownership and finalizer boundaries.**
  - [x] **011.4.4 Define the deferred durability and recursive-cleanup scope.**
- [x] **011.5 Implement VM/native paths and diagnostics.**
  - [x] **011.5.1 Implement the lexical path owner without linking the legacy duplicate filesystem ABI.**
  - [x] **011.5.2 Connect semantic analysis, VM registration, LLVM native lowering, and native runtime symbols.**
  - [x] **011.5.3 Add path-specific diagnostics and overflow/error reporting.**
  - [x] **011.5.4 Implement file, directory, permission, and temporary-resource owners.**
    - [x] **011.5.4.1 Extend the semantic contract and public `std.fs` surface.**
    - [x] **011.5.4.2 Implement the VM owner and deterministic directory ordering.**
    - [x] **011.5.4.3 Implement the native owner and deterministic directory ordering.**
    - [x] **011.5.4.4 Add a VM/native temporary-resource and cleanup fixture.**
  - [x] **011.5.5 Implement checked filesystem wrappers over the canonical error record.**
    - [x] **011.5.5.1 Define operation-local stable error records and errno mapping.**
    - [x] **011.5.5.2 Add VM checked wrappers and owned object payloads.**
    - [x] **011.5.5.3 Add native checked wrappers and tagged payload transport.**
    - [x] **011.5.5.4 Preserve original payloads in untyped VM/native catches.**
- [x] **011.6 Add server, game, tool, negative, and parity tests.**
  - [x] **011.6.1 Add a lexical `std.path` VM/native product fixture.**
  - [x] **011.6.2 Add filesystem, traversal, platform, and negative fixtures.**
  - [x] **011.6.3 Add server, game, and tool filesystem product fixtures.**
  - [x] **011.6.4 Add an aggregate VM/native filesystem and path parity gate.**

### VJLANG-LT-012 — Process, command, and environment library

Ordered subtasks:

- [x] **012.1 Define process handles and ownership.**
- [x] **012.2 Define stdin/stdout/stderr and exit status.**
- [x] **012.3 Define timeout, cancellation, signal, and environment behavior.**
- [x] **012.4 Reject unsafe shell-string defaults.**
- [x] **012.5 Implement and test VM/native behavior.**
  - [x] **012.5.1 Add the public `std.process` argv spawn/run/wait/close surface.**
  - [x] **012.5.2 Implement the VM process owner and exit-status transport.**
  - [x] **012.5.3 Implement the native process owner and exit-status transport.**
  - [x] **012.5.4 Add VM/native positive, negative, and shell-rejection fixtures.**

### VJLANG-LT-013 — Network foundation library

Ordered subtasks:

- [x] **013.1 Define TCP, UDP, listener, connection, and address types.**
- [x] **013.2 Define timeout, cancellation, half-close, and full-close behavior.**
- [x] **013.3 Define resource and task integration.**
- [x] **013.4 Implement loopback and failure fixtures.**
- [x] **013.5 Add native target and clean-environment verification.**
- [x] **013.6 Keep HTTP as a library layer, not a language identity.**

### VJLANG-LT-014 — Database boundary

Ordered subtasks:

- [x] **014.1 Inventory supported drivers and capability gaps.**
- [x] **014.2 Define connections, pools, transactions, and statement ownership.**
- [x] **014.3 Define parameter binding, result-set lifetime, and conversion rules.**
- [x] **014.4 Define migration and failure-recovery entry points.**
- [x] **014.5 Verify VM/native and abandoned-resource cleanup.**

### VJLANG-LT-015 — Serialization and configuration

Ordered subtasks:

- [x] **015.1 Define JSON, text, binary, and configuration boundaries.**
- [x] **015.2 Preserve explicit `JsonValue` to static-type conversion.**
- [x] **015.3 Define schema errors, unknown fields, nullability, and defaults.**
- [x] **015.4 Implement product-shaped configuration fixtures.**
- [x] **015.5 Verify VM/native, diagnostics, formatter, and documentation.**

### VJLANG-LT-016 — Logging and structured diagnostics

Ordered subtasks:

- [x] **016.1 Define levels, fields, contexts, and error correlation.**
- [x] **016.2 Define output sinks and resource ownership.**
- [x] **016.3 Define redaction and secret handling.**
- [x] **016.4 Add server, game, and tool examples.**
- [x] **016.5 Add deterministic test output and failure diagnostics.**

### VJLANG-LT-017 — Time, timezone, randomness, and identifiers

Ordered subtasks:

- [x] **017.1 Define wall-clock versus monotonic time.**
- [x] **017.2 Define timezone and formatting behavior.**
- [x] **017.3 Define seeded and cryptographic randomness boundaries.**
- [x] **017.4 Define identifier generation and serialization.**
- [x] **017.5 Add deterministic tests and platform checks.**

### VJLANG-LT-018 — Collections, iterators, and common algorithms

Ordered subtasks:

- [x] **018.1 Audit current arrays, tuples, maps, sets, and iteration.**
- [x] **018.2 Identify the smallest missing product operations.**
- [x] **018.3 Define mutation, equality, ordering, hashing, and serialization.**
- [x] **018.4 Implement generic and native behavior without duplicate concepts.**
- [x] **018.5 Add server, game, compiler-tool, negative, and parity tests.**

### VJLANG-LT-019 — Resource-handle helper APIs

Ordered subtasks:

- [x] **019.1 Inventory files, sockets, database, process, and native handles.**
- [x] **019.2 Define explicit ownership and `defer` patterns.**
- [x] **019.3 Define GC interaction and abandoned-handle cleanup.**
- [x] **019.4 Add diagnostics for invalid use and double close.**
- [x] **019.5 Verify all supported resource types.**

### VJLANG-LT-020 — CLI, arguments, and exit-code conventions

Ordered subtasks:

- [x] **020.1 Define argument parsing and help output.**
- [x] **020.2 Define subcommands, environment overrides, and configuration.**
- [x] **020.3 Define exit codes and error-to-exit mapping.**
- [x] **020.4 Add completion/diagnostic behavior where supported.**
- [x] **020.5 Build one durable compiler-tool fixture.**

### VJLANG-LT-021 — Stage Two acceptance

Ordered subtasks:

- [x] **021.1 Run all standard-library contract checkers.**
- [x] **021.2 Verify three product users for every promoted capability.**
- [x] **021.3 Verify naming, editor, formatter, documentation, and parity.**
- [x] **021.4 Publish the coverage and explicitly deferred-capability matrix.**
- [x] **021.5 Create an independently reviewable change record.**

Acceptance: the three product classes no longer require private duplicate
libraries for promoted system capabilities.

## 6. Stage Three — GC, performance, and runtime observability

**Stage exit goal:** developers can measure and control runtime behavior without
VJ claiming unsupported hard-real-time guarantees.

### VJLANG-LT-022 — Establish product performance baselines

Ordered subtasks:

- [x] **022.1 Define reproducible environments and inputs.**
- [x] **022.2 Add server request, connection, and database benchmarks.**
- [x] **022.3 Add game frame, resource-load, and state-update benchmarks.**
- [x] **022.4 Add compiler-tool scan, parse, and parallel-work benchmarks.**
- [x] **022.5 Record VM/native results and allowed variation.**

### VJLANG-LT-023 — Complete GC observability APIs

Ordered subtasks:

- [x] **023.1 Inventory current heap, allocation, pause, root, and finalizer data.**
- [x] **023.2 Define stable diagnostic versus internal runtime interfaces.**
- [x] **023.3 Expose heap size, allocation rate, pause time, incremental steps,
  live objects, and root sources.**
- [x] **023.4 Add structured export for benchmark and bug reports.**
- [x] **023.5 Verify overhead and failure behavior.**

### VJLANG-LT-024 — Define GC control boundaries

Ordered subtasks:

- [x] **024.1 Define incremental budgets and manual collection.**
- [x] **024.2 Define memory limits and allocation-failure behavior.**
- [x] **024.3 Define background collection policy.**
- [x] **024.4 Define which controls are appropriate for servers, games, and tools.**
- [x] **024.5 Add regression tests for each supported control.**

### VJLANG-LT-025 — Audit long-lived objects and resource leaks

Ordered subtasks:

- [x] **025.1 Audit closures, collections, module caches, and native handles.**
- [x] **025.2 Audit tasks, futures, errors, and suspended execution state.**
- [x] **025.3 Add retention and release fixtures.**
- [x] **025.4 Verify finalizers, pinning, write barriers, and roots.**
- [x] **025.5 Record unresolved ownership issues as finite tasks.**

### VJLANG-LT-026 — Establish performance regression gates

Ordered subtasks:

- [x] **026.1 Select stable metrics and measurement commands.**
- [x] **026.2 Define baseline storage and comparison format.**
- [x] **026.3 Define acceptable variation and noisy-measurement policy.**
- [x] **026.4 Add CI/local gate integration.**
- [x] **026.5 Separate observations from portability or hard-real-time claims.**

### VJLANG-LT-027 — Stage Three acceptance

Ordered subtasks:

- [x] **027.1 Verify all performance and GC evidence.**
- [x] **027.2 Publish the runtime observability reference.**
- [x] **027.3 State the GC-default and non-hard-real-time boundary.**
- [x] **027.4 Run product fixtures under measured conditions.**
- [x] **027.5 Create an independently reviewable change record.**

Acceptance: developers can measure and control runtime behavior without VJ
claiming unsupported hard-real-time guarantees.

## 7. Stage Four — Three real product validations

**Stage exit goal:** VJ can build, run, test, and diagnose durable examples in
three distinct product categories.

### VJLANG-LT-028 — Build the server product fixture

Ordered subtasks:

- [x] **028.1 Define configuration, logging, networking, database, task, and
  shutdown requirements.**
- [x] **028.2 Implement the smallest complete server.**
- [x] **028.3 Add failure injection and recovery paths.**
- [x] **028.4 Run VM/native and clean-environment checks.**
- [x] **028.5 Preserve it as a long-term regression fixture.**

### VJLANG-LT-029 — Complete server VM/native acceptance

Ordered subtasks:

- [x] **029.1 Define observable outputs and protocol fixtures.**
- [x] **029.2 Compare VM/native responses, errors, logs, and exit behavior.**
- [x] **029.3 Add module, package, FFI, and resource cases.**
- [x] **029.4 Add repeatable build and run commands.**

### VJLANG-LT-030 — Complete server concurrency/resource/GC validation

Ordered subtasks:

- [x] **030.1 Exercise concurrent requests and cancellation.**
- [x] **030.2 Exercise database and socket cleanup.**
- [x] **030.3 Exercise GC pressure and latency observation.**
- [x] **030.4 Exercise process restart and partial failure.**
- [x] **030.5 Record limits without overstating guarantees.**

### VJLANG-LT-031 — Build the game-loop product fixture

Ordered subtasks:

- [x] **031.1 Define frame update, input, state, resource, and exit behavior.**
- [x] **031.2 Implement a minimal deterministic loop.**
- [x] **031.3 Add background resource loading and cancellation.**
- [x] **031.4 Verify state update and resource cleanup.**
- [x] **031.5 Preserve it as a long-term regression fixture.**

### VJLANG-LT-032 — Validate game runtime boundaries

Ordered subtasks:

- [x] **032.1 Measure frame time and allocation behavior.**
- [x] **032.2 Test GC controls at frame boundaries.**
- [x] **032.3 Test background tasks and deterministic shutdown.**
- [x] **032.4 Verify native host integration boundaries.**
- [x] **032.5 Document what is not a core-language guarantee.**

### VJLANG-LT-033 — Define graphics/audio/input host contracts

Ordered subtasks:

- [x] **033.1 Inventory the minimum host interfaces needed by the fixture.**
- [x] **033.2 Define ownership and failure behavior for host resources.**
- [x] **033.3 Define VM/native and platform boundaries.**
- [x] **033.4 Keep engine-specific features outside core syntax.**
- [x] **033.5 Add an integration fixture or a finite deferred record.**

### VJLANG-LT-034 — Build the compiler/automation tool fixture

Ordered subtasks:

- [x] **034.1 Define file scan, parse, diagnostic, and parallel-processing needs.**
  Evidence: `docs/plan/vj-language-stage-four-tool-fixture-requirements-2026-07-30.md`;
  `python3 scripts/checks/stages/check_vj_stage_four_tool_fixture_requirements_contract.py`.
- [x] **034.2 Implement the minimal tool with typed errors.**
  Evidence: `tests/misc/testStageFourToolProduct.vj` (`TOOL-IO-001` diagnostic);
  VM/native via `make check-vj-stage-four-tool`.
- [x] **034.3 Add cancellation, progress, logging, and exit codes.**
  Evidence: cancel unused scan + progress counters + in-process logs + exit `1`
  on scan failure; observable `STAGE4_TOOL completed=3 failed=1 cancelled=1 diags=1 exit=1`.
- [x] **034.4 Verify large-input and failure behavior.**
  Evidence: >10KiB `large.vj` scan succeeds; missing-file scan fails with typed diag.
- [x] **034.5 Preserve it as a long-term regression fixture.**
  Evidence: `docs/plan/vj-language-stage-four-tool-regression-preservation-2026-07-30.md`;
  `python3 scripts/checks/stages/check_vj_stage_four_tool_regression_contract.py`;
  `make check-vj-stage-four-tool`.

### VJLANG-LT-035 — Validate CLI and tool failure behavior

Ordered subtasks:

- [x] **035.1 Define commands, arguments, help, and configuration.**
  Evidence: `docs/plan/vj-language-stage-four-tool-cli-contract-2026-07-30.md`;
  `python3 scripts/checks/stages/check_vj_stage_four_tool_cli_contract.py`.
- [x] **035.2 Define stable exit-code mapping.**
  Evidence: exit `0..5` locked in the CLI contract and
  `tests/misc/testStageFourToolCli.vj`.
- [x] **035.3 Test malformed input, missing files, permission failures, and
  partial results.**
  Evidence: usage/config failures; missing path; `setPermissions(0)` denial;
  partial `1/2` scan aggregate exit `1`.
- [x] **035.4 Verify diagnostics and logs are actionable.**
  Evidence: `vjtool: <kind>: <message>` + help hints; path-named IO/permission
  diags; secrets omitted. Observable
  `STAGE4_TOOL_CLI usage=ok config=ok partial=1/2 diags=3 exit=1`.
  `make check-vj-stage-four-tool-cli` verifies.

### VJLANG-LT-036 — Complete tool VM/native acceptance

Ordered subtasks:

- [x] **036.1 Compare outputs, diagnostics, exit codes, and files.**
  Evidence: `docs/plan/vj-language-stage-four-tool-vm-native-compare-2026-07-30.md`;
  `./scripts/checks/stages/check_vj_stage_four_tool_vm_native_compare.sh`.
- [x] **036.2 Add cross-module and package cases.**
  Evidence: `tests/misc/stageFourToolScan.vj` imported by the product fixture;
  `./scripts/checks/stages/check_vj_stage_four_tool_module_package.sh` (+ `test-package` /
  `test-ffi`).
- [x] **036.3 Add native relocation and clean-environment checks.**
  Evidence: `./scripts/checks/stages/check_vj_stage_four_tool_clean_env.sh` (`env -i`);
  relocation optional via `VJ_RELEASE_STAGE_ROOT` (deferred without stage root).
- [x] **036.4 Preserve the parity matrix row.**
  Evidence: matrix + `vj-language-stage-four-tool-parity-matrix-row-2026-07-30.md`;
  `make check-vj-stage-four-tool-acceptance`.

### VJLANG-LT-037 — Stage Four acceptance

Ordered subtasks:

- [x] **037.1 Verify server, game, and tool fixtures from clean workspaces.**
  Evidence: locked command set in
  `docs/plan/vj-language-stage-four-acceptance-commands-2026-07-30.md`;
  server/tool clean-env + game product gates via
  `make check-vj-stage-four-acceptance`.
- [x] **037.2 Run all VM/native, product, resource, and diagnostics gates.**
  Evidence: `./scripts/checks/stages/check_vj_stage_four_acceptance.sh` runs server, game,
  and tool Makefile lanes including package/FFI and concurrency/GC.
- [x] **037.3 Confirm each fixture remains a durable regression program.**
  Evidence: `docs/plan/vj-language-stage-four-regression-durability-2026-07-30.md`;
  `python3 scripts/checks/stages/check_vj_stage_four_regression_durability_contract.py`.
- [x] **037.4 Fix language/runtime root causes found by product testing.**
  Evidence: `docs/plan/vj-language-stage-four-root-cause-log-2026-07-30.md`
  (`S4-RC-001`…`004`); no open Stage Four blocker.
- [x] **037.5 Create an independently reviewable change record.**
  Evidence: `docs/completed/vj-language-stage-four-acceptance-2026-07-30.md`;
  `python3 scripts/checks/stages/check_vj_stage_four_acceptance_record_contract.py`.

## 8. Stage Five — Release, ecosystem, and language-evolution governance

**Stage exit goal:** another developer can install VJ, learn the language,
build the three minimal products, and upgrade without undocumented semantic
surprises.

### VJLANG-LT-038 — Stabilize the CLI and tool inventory

Ordered subtasks:

- [x] **038.1 Inventory compiler, runner, tester, formatter, diagnostics,
  debugger, profiler, and package commands.**
  Evidence: `docs/plan/vj-language-stage-five-cli-inventory-2026-07-30.md`.
- [x] **038.2 Define stable command names, output, and exit codes.**
  Evidence: public `vj` help/version/unknown/run/build contracts in the same
  inventory doc.
- [x] **038.3 Separate public tools from development-only binaries.**
  Evidence: public vs excluded tiers aligned with product-direction CLI table
  (`vj` / gated aux vs `vjpm`/debug/benchmarks).
- [x] **038.4 Add command inventory and smoke gates.**
  Evidence: `make check-vj-stage-five-cli-inventory`
  (contract + `check_vj_stage_five_cli_smoke.sh`).

### VJLANG-LT-039 — Verify clean-environment installation

Ordered subtasks:

- [x] **039.1 Define supported Linux/macOS targets and prerequisites.**
  Evidence: `docs/plan/vj-language-stage-five-clean-install-2026-07-30.md`.
- [x] **039.2 Build dependency-closed archives from explicit staging.**
  Evidence: host `install-vj-release` + tar archive of `zig-out/<subpath>/`.
- [x] **039.3 Verify extraction, relocation, version reporting, and PATH use.**
  Evidence: extract → relocate → `bin/vj --version`/`--help` with
  `PATH=/nonexistent`.
- [x] **039.4 Run the three product fixtures on clean hosts.**
  Evidence: Stage Four server/game/tool fixtures via staged `bin/vj` under
  clean PATH in `scripts/checks/stages/check_vj_stage_five_clean_install.sh`.
- [x] **039.5 Record unavailable targets without claiming completion.**
  Evidence: `docs/plan/vj-language-stage-five-clean-install-evidence-2026-07-30.md`
  (`unavailable / unverified` for non-host targets).
  `make check-vj-stage-five-clean-install` verifies.

### VJLANG-LT-040 — Complete the minimum package ecosystem

Ordered subtasks:

- [x] **040.1 Freeze package identity, versions, manifests, and lock files.**
  Evidence: `docs/plan/vj-language-stage-five-package-ecosystem-2026-07-30.md`
  (`vj.json` / `vj.lock` / `vj_packages`).
- [x] **040.2 Define checksums, cache, offline installation, and failure recovery.**
  Evidence: same contract — lock digests, cache clean, file/local offline,
  fail-closed missing/non-file registry.
- [x] **040.3 Verify local/file package sources and dependency closure.**
  Evidence: `zig build test-package` (33 + 53) via package ecosystem gate.
- [x] **040.4 Define public registry and authentication as separate future scope.**
  Evidence: `040.4` future-scope table; non-file registry rejected.
- [x] **040.5 Add package VM/native and clean-environment fixtures.**
  Evidence: `scripts/checks/stages/check_vj_stage_five_package_clean_env.sh`;
  `make check-vj-stage-five-package-ecosystem`.

### VJLANG-LT-041 — Publish standard-library and product documentation

Ordered subtasks:

- [x] **041.1 Write the language introduction and gradual-typing guide.**
  Evidence: `docs/guides/vj-language-introduction.md`.
- [x] **041.2 Write server, game, and tool tutorials.**
  Evidence: `docs/guides/vj-product-tutorials.md` (Stage Four fixtures).
- [x] **041.3 Document task, resource, error, GC, and native boundaries.**
  Evidence: `docs/guides/vj-runtime-boundaries.md` (+ task/GC references).
- [x] **041.4 Audit every example for camelCase VJ naming.**
  Evidence: `scripts/checks/stages/check_vj_stage_five_product_docs_contract.py` fence audit.
- [x] **041.5 Remove claims for reserved, experimental, or host-only features.**
  Evidence: `docs/guides/vj-documentation-claim-wall-2026-07-30.md`;
  `make check-vj-stage-five-product-docs`.

### VJLANG-LT-042 — Establish the language change proposal process

Ordered subtasks:

- [x] **042.1 Require a product problem and reproducing fixture.**
  Evidence: `docs/plan/vj-language-change-proposal-process-2026-07-30.md` §042.1.
- [x] **042.2 Require the library/API alternative analysis.**
  Evidence: process §042.2 + proposal template.
- [x] **042.3 Require syntax, type, runtime, VM/native, diagnostics, formatter,
  editor, documentation, and migration impact.**
  Evidence: process impact table §042.3.
- [x] **042.4 Require positive, negative, cross-module, parity, and product tests.**
  Evidence: process §042.4.
- [x] **042.5 Connect every proposal to the foundation change gate.**
  Evidence: process §042.5 cites `vj-language-foundation-change-gate-2026-07-29.md`;
  template + `make check-vj-stage-five-change-proposal-process`.

### VJLANG-LT-043 — Establish compatibility and migration policy

Ordered subtasks:

- [x] **043.1 Define semantic versioning boundaries.**
  Evidence: `docs/plan/vj-language-compatibility-migration-policy-2026-07-30.md` §043.1.
- [x] **043.2 Define deprecation diagnostics and migration windows.**
  Evidence: policy §043.2 announce/window/remove.
- [x] **043.3 Define formatter and automated-migration responsibilities.**
  Evidence: policy §043.3 (`vjfmt` format-only).
- [x] **043.4 Reject implicit compatibility aliases that hide design errors.**
  Evidence: policy §043.4 + claim wall alignment.
- [x] **043.5 Add compatibility fixtures for every supported migration.**
  Evidence: `tests/misc/testStageFiveCompatibilityCamelCase.vj`;
  `make check-vj-stage-five-compatibility-migration`.

### VJLANG-LT-044 — Establish continuous quality gates

Ordered subtasks:

- [x] **044.1 Gate syntax, editor, type, collection, module, package, and FFI
  contracts.**
  Evidence: `docs/plan/vj-language-stage-five-quality-gates-2026-07-30.md` §044.1.
- [x] **044.2 Gate VM/native parity and product fixtures.**
  Evidence: quality gates invoke Stage Four acceptance + Stage Five product lanes.
- [x] **044.3 Gate performance, GC observations, and release staging.**
  Evidence: perf gate + observability contract + clean-install in aggregate.
- [x] **044.4 Store immutable commands, artifacts, and results.**
  Evidence: aggregate script prints commands; clean-install evidence doc.
- [x] **044.5 Fail closed when evidence is missing or stale.**
  Evidence: `make check-vj-stage-five-quality-gates` fails on first error.

### VJLANG-LT-045 — Stage Five final acceptance

Ordered subtasks:

- [x] **045.1 Install VJ in a clean environment.**
  Evidence: clean-install lane inside quality/acceptance aggregates (`039`).
- [x] **045.2 Build and run the server, game, and compiler-tool products.**
  Evidence: `make check-vj-stage-four-acceptance` in the quality bundle.
- [x] **045.3 Verify version, documentation, standard library, tools, and
  error contracts.**
  Evidence: CLI inventory, product docs, package ecosystem, foundation contract.
- [x] **045.4 Verify the complete quality and release evidence bundle.**
  Evidence: `make check-vj-stage-five-quality-gates`.
- [x] **045.5 Record the next bounded language scope, if any.**
  Evidence: `docs/completed/vj-language-stage-five-acceptance-2026-07-30.md`;
  `make check-vj-stage-five-acceptance`.

Acceptance: only after this task may the project consider larger additions
such as async syntax, channels, actors, or advanced type-system features.

## 9. Stage completion standard

A stage is complete only when:

- every parent task and ordered subtask has implementation or an explicit,
  owner-approved deferral;
- code, tests, documentation, editor support, and VM/native paths agree;
- positive, negative, cross-module, and product evidence exists;
- no compatibility shim replaces a root-cause fix;
- an independently reviewable change record exists; and
- later work does not depend on an unverified claim.

## 10. Current execution order

The long-term foundation queue `VJLANG-LT-001` … `VJLANG-LT-045` is complete.

1. Do not reopen completed Stage One–Five LT buckets without a new product
   reproduction and owner task;
2. Enter new language work only through
   `docs/plan/vj-language-change-proposal-process-2026-07-30.md` and the
   foundation change gate;
3. Keep `make check-vj-stage-five-acceptance` green as the Stage Five
   regression entry point;
4. Keep release, Workflow, Canvas, and other product-specific work under
   their own owner plans; do not create language features to bypass this queue.
5. Post-LT language-stdlib deferred ownership lives in
   `docs/plan/vj-language-stdlib-layering-deferred-triage-2026-07-30.md`.
   `VJLANG-STDLIB-LAYER-001` (triage) is published.
   `VJLANG-STDLIB-LAYER-002.1` through `002.5` (`std.args` / `exit`,
   public `std.log`, public `std.fs` file/directory handles,
   first-class `std.bytes` binary surface, filesystem-aware
   `resolveWithin` / symlink resolve, and `VJLANG-STDLIB-LAYER-002.6`
   public seeded PRNG with CSPRNG boundary) are complete.
   `VJLANG-STDLIB-LAYER-002` is fully shipped.
   `VJLANG-STDLIB-LAYER-003.1` (Driver SPI contract) is complete
   (`docs/plan/vj-language-database-driver-spi-contract-2026-07-31.md`).
   `VJLANG-STDLIB-LAYER-003.2` (public `DbPool` / `DbStatement` shapes)
   is complete (`stdlib/std/db.vj`, `tests/misc/testStdDbPoolStatement.vj`,
   `scripts/checks/language/stdlib/check_vj_std_db_pool_statement.sh`).
   `VJLANG-STDLIB-LAYER-003.3` (prove SQLite L3 / out-of-tree SPI fixture)
   is complete: SPI dispatch fix in `include/vj/db.hpp` + `src/stdlib/db.cpp`
   (connection-header polymorphic dispatch), fictional driver fixture in
   `tests/stdlib/test_db_spi_fixture.cpp`, checker
   `scripts/checks/language/check_vj_database_spi_fixture.sh`.
   `VJLANG-STDLIB-LAYER-003.4` (ecosystem docs / deferred-matrix sync) is
   complete (`scripts/checks/language/check_vj_database_ecosystem_docs_contract.py`).
   **`VJLANG-STDLIB-LAYER-003` is complete.** There is no further unchecked
   `VJLANG-STDLIB-LAYER-*` item in
   `docs/plan/vj-language-stdlib-layering-deferred-triage-2026-07-30.md`.
   Promoted C-class library follow-ups are owned by
   `docs/plan/vj-language-c-class-followup-2026-07-31.md`
   (`VJLANG-CWAVE-001`…`003`); **all complete**. Further language-stdlib
   syntax work requires a new owner task or an accepted `042` proposal.
   Do not treat PostgreSQL/MySQL drivers as language stdlib work; they are
   L4 ecosystem packages behind the Driver SPI.
