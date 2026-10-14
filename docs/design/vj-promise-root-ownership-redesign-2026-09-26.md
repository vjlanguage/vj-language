# VJ Promise Root Ownership Redesign

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-26
**Status:** the reaction-owner correction is implemented and validated on the
ordinary HTTP request path; the global-root-walk redesign remains open.
**Scope:** JavaScript-compatible Promise records, managed Promise wrapper
objects, asynchronous completion ownership, and GC root enumeration.

## Decision to make

VJ must stop making every Promise record a process-wide garbage-collector root.
The current design scans a global registry while holding one mutex at every
collection. Ordinary asynchronous HTTP routes also leave one settled registry
record per request after the wrapper object has been collected. This design
checkpoint separates the two costs and defines the evidence needed before
changing Promise ownership.

The immediate objective is not to replace the GC algorithm. It is to make each
managed value reachable through its actual language owner, and each native
asynchronous completion reachable through an explicit external owner. A
per-VM index alone would not fix records that remain after their managed
Promise object and all pending work are gone.

## Measured evidence

### Sustained ordinary-path profile

An 8-second Apple Time Profiler capture was attached after the ordinary
`vj run vjblog/api.vj` benchmark had been serving requests for about ten
seconds. The run used 300,000 requests, concurrency 16, keep-alive, the
populated response fixture, full status/body validation, and graceful
shutdown. The CPU-only table contains 9,257 rows across the service and
database-worker threads. Resolving the table's deduplicated stack references
shows 8,346 samples on the service owner thread.

| Stack frame | Inclusive service-owner samples | Owner samples |
|---|---:|---:|
| `js_promise_for_each_root_for_vm_impl` | 3,918 | 8,346 |
| `for_each_root_locked` | 3,282 | 8,346 |
| `vj_runtime_feedback_record_call` | 297 | 8,346 |
| `get_or_create_operation` | 83 | 8,346 |

These are inclusive stack occurrences, not exclusive CPU shares. The first
two functions are nested and must not be added together. They show that the
Promise-root walk is a frequent owner-thread path during sustained traffic;
they do not measure its exact exclusive time. Generated/native frames were
not all symbolized. The trace is diagnostic and its timing is not benchmark
evidence.

### Promise-record lifecycle reproduction

The benchmark runner's diagnostic mode writes a Promise registry snapshot
before and after two explicit full collections. With a populated fixture,
status/body validation, and graceful shutdown, the following ReleaseFast
diagnostic runs produced these records:

| Workload | Requests | Records after two full collections | Managed Promise wrapper objects after GC |
|---|---:|---:|---:|
| `GET /health` | 1 | 0 | 0 |
| Mixed `/health,/api/posts,/api/metadata` | 10,000 | 6,666 | 0 |
| Mixed `/health,/api/posts,/api/metadata` | 100,000 | 66,666 | 0 |
| `GET /api/posts` | 5,000 | 5,000 | 0 |
| `GET /api/metadata` | 5,000 | 5,000 | 0 |

The mixed result scales exactly with its two asynchronous routes at this
sampling ratio. Both isolated asynchronous routes retain one record per
request after two collections. The remaining records are fulfilled, have one
reference each, and have no reactions, settle subscribers, native Future
association, or Promise wrapper object. These observations prove that the
registry retains completed records after the corresponding managed wrapper is
gone. They do not yet identify which creation/retain path fails to release the
final reference.

The raw lifecycle snapshots and their structured summary are retained in the
[Promise root ownership evidence directory](../research/evidence/vj-promise-root-ownership-2026-09-26/README.md).

The 5,000-request `/api/posts` snapshot provides a useful boundary correlation:
`_call_fn2_value` returned 5,001 Promises with one returned-root addition each
(4,970 baseline-tier calls and 31 interpreter calls). The same snapshot records
5,001 Future-result release callbacks, all matched to their returned roots, and
zero returned roots after the full collections. This identifies the dynamic
handler-return boundary as the Promise-producing call path and shows that its
temporary GC roots were removed. It does not explain the remaining Promise
record reference: GC-root registration and Promise-handle ownership are
separate lifetime systems.

### Reference-event attribution

A diagnostic reference-event trace was captured from five validated populated
`GET /api/posts` requests using the ordinary benchmark path. The trace
identifies five surviving handles (5, 10, 15, 20, and 25) as async-body
Promises that were also resolved with another Promise. Each handle follows the
same reference sequence:

| Owner transition | Reference count |
|---|---:|
| Promise record created | 1 |
| Async-body completion callback retains it | 2 |
| Thenable assimilation stores a reaction and retains it | 3 |
| Async-body completion callback releases it | 2 |
| ReactionJob retains it | 3 |
| ReactionJob completes and releases its reference | 2 |
| GC reclaims the managed Promise wrapper and releases it | 1 |

The post-GC snapshot contains exactly five fulfilled records at `refs=1`, with
no pending reactions, subscribers, or native Future association. The final
reference is the thenable-assimilation retain. The assimilation reaction is
stored on the other Promise and later moved into a ReactionJob.
`enqueue_reaction_job_locked()` acquires another reference for that job, but
completion releases only the job's reference. The reaction-list reference is
lost when the parent reaction vector is cleared. This is the specific root
cause of retained records in this reproduction.

Each lifecycle run validated every response body and exited cleanly. Statistics
were enabled and two full collections were forced, so all lifecycle-run
timings are excluded from performance comparisons. The 100,000-request
snapshot recorded 1,537 total collections and about 1.48 seconds of VM GC time;
those figures include instrumentation and the forced collections and are not
timing claims.

The benchmark runner reports artifact selection as unverified. The ordinary
command path starts the API using the selected linked startup image, but this
run does not satisfy the repository's separate startup-artifact evidence gate.
No VJ/Node performance claim follows from this profile or these lifecycle
snapshots.

## Current implementation and root cause

`JsPromiseRecord` is a native C++ allocation stored in a process-global
`unordered_map<handle, record*>`. Each record stores its owner VM, state,
settled result, reactions, subscribers, and optional native Future. The
`VjJsPromiseObject` stored in the managed heap contains only the integer handle.
Promise result ownership is retained separately from the wrapper.

At every GC, `vj_stdlib_promise_mark_roots()` calls
`js_promise_for_each_root_for_vm_impl()`. That function acquires the global
Promise mutex and walks every record in the process-wide map, filtering by
owner VM only after visiting each entry. It then walks pending reaction jobs
under the same lock and calls the GC marker while holding that lock. Thus the
cost is at least O(P) per collection, where P is every process-wide Promise
record, including records for other VMs and completed records whose wrappers
are no longer managed objects.

The source also shows that a collected `VJ_OBJ_JS_PROMISE` wrapper should
release its handle from `vj_free_object_impl()`. The lifecycle snapshot
contradicts the expected final ownership result: after two full collections,
the VM reports no Promise wrapper objects, while thousands of fulfilled
records remain at reference count one. The exact unmatched ownership edge is
now attributed to a thenable-assimilation reaction reference that is retained
when stored on a Promise and retained a second time when moved into a
ReactionJob. Do not treat replacing the global map with per-VM maps as a fix;
that would leave the per-request retained-record growth intact and would still
scan settled records at every collection.

## Mature-runtime comparison

V8 represents `JSPromise` as a managed heap object. Its `reactions_or_result`
field contains the pending reaction list or, after settlement, the result.
The two meanings share one field because only one is live at a time. Ordinary
heap tracing follows that field from a reachable Promise; V8 does not make
every settled Promise a process-wide root. See the primary-source
[`JSPromise` layout](https://github.com/v8/v8/blob/main/src/objects/js-promise.tq)
and its [C++ object contract](https://github.com/v8/v8/blob/main/src/objects/js-promise.h).
V8's `PromiseReaction` carries its handlers and `promise_or_capability`; when
the parent settles, V8 turns the stored reaction into a PromiseReactionJob
before queueing it. See the primary-source
[reaction-job implementation](https://github.com/v8/v8/blob/main/src/builtins/promise-reaction-job.tq)
and [Promise abstract operations](https://github.com/v8/v8/blob/main/src/builtins/promise-abstract-operations.tq).
The transferable mechanism is explicit ownership across the pending-reaction
and queued-job boundary. VJ should transfer the strong derived-handle owner
from the parent reaction list into the job instead of acquiring a second
owner.

Go's collector enumerates explicit root classes, including goroutine stacks,
data, BSS, and special runtime roots, before recursively scanning reachable
heap objects. Its runtime requires pointers outside scanned stacks to be
registered as explicit roots. This supports keeping external asynchronous
ownership explicit and bounded; it does not justify registering every
completed language object as a root. See Go's primary-source
[`mgcmark.go`](https://github.com/golang/go/blob/master/src/runtime/mgcmark.go)
and [`runtime/HACKING.md`](https://github.com/golang/go/blob/master/src/runtime/HACKING.md).

The suitable VJ principle is **trace language-owned state from the reachable
language object, and root only external state whose lifetime crosses the
managed heap boundary**. V8's exact representation cannot be copied directly:
VJ exposes integer handles through a C API and permits completion callbacks
from native worker threads. Go's stack-root scheme also cannot be copied
directly because VJ has a separate Promise subsystem and a conservative,
non-moving object heap.

## Reaction ownership decision

The implemented fix defines one strong-reference owner for every derived
Promise in a pending reaction and transfers that owner when the reaction
becomes a queued job. This closes the observed duplicate retain and also protects ordinary
`.then` and `.finally` reactions if their returned wrapper becomes unreachable
before the parent settles.

- A pending reaction stored in `JsPromiseRecord::reactions` owns one reference
  to its derived Promise. This applies to thenable assimilation, `.then`, and
  `.finally`.
- A pending settlement subscriber owns one reference to its Promise until its
  callback runs or its subscription is explicitly canceled. This prevents a
  suspended await bridge from depending on a wrapper that GC may reclaim.
- When settlement moves that reaction into a `ReactionJob`, ownership moves
  with it. Queue insertion must not retain a second reference.
- Attaching a reaction to an already-settled parent creates a job directly and
  acquires exactly one reference for that job.
- A completed or canceled job releases its reference exactly once. If queue
  insertion fails after taking ownership, the failed insertion returns that
  owner to the caller for release.
- Settlement invokes each stored subscriber outside `promise_lock()` and then
  releases the subscriber's Promise owner exactly once.
- A reference reaching zero while `promise_lock()` is held removes the record
  from the registry immediately, but releases its Future/result resources only
  after leaving the lock. This deferred-finalization path must not leave
  zero-reference records in the root map.
- The managed wrapper owns its initial reference independently. Collecting the
  wrapper releases that reference; it does not release a reaction-list or job
  owner.

This is an ownership correction, not a special route optimization. Existing
Promise, thenable-adoption, pending-reaction, and async-await semantic tests
pass. The ordinary HTTP lifecycle reproduction below also verifies that
fulfilled Promise records return to zero after two full collections. A
dedicated forced-GC test for a `.then` wrapper collected before its parent
settles remains outstanding.

## Implementation and correctness evidence

The implementation now retains a derived Promise when a pending reaction is
inserted, transfers that reference to the queued `ReactionJob` at settlement,
and releases it on job completion, discard, or enqueue failure. Settlement
subscribers similarly hold their Promise until their callback finishes.
Records whose reference count reaches zero under `promise_lock()` are unlinked
immediately and finalized after the lock is released; finalization also
releases any still-pending reaction or subscriber owners.

The ReleaseFast ordinary benchmark runner served 100 populated `GET /api/posts`
requests at concurrency 16. It validated all 100 status codes and response
bodies and shut down cleanly. With two forced full collections, the Promise
registry decreased from 190 fulfilled records at one reference each to zero
records. The diagnostic reference trace is retained with the lifecycle
snapshot and benchmark output in the evidence directory. Artifact-selection
evidence is still unverified for this run, and forced collections and
reference tracing were enabled; this is lifecycle correctness evidence only,
not a performance comparison.

The following checks passed after the ownership change:

- `zig build test-async --cache-dir /private/tmp/vj-zig-cache-vj-buildroot-check-20260926 -Doptimize=ReleaseFast`: 62/62 tests passed.
- `vj run tests/misc/testPromiseThenCatchFinally.vj`.
- `vj run tests/misc/testAsyncReturnsPromise.vj`.
- `vj run tests/misc/testPromiseThenableAdopt.vj`.
- `vj run tests/misc/testPromiseReactionMicrotask.vj`.
- `vj run tests/misc/testPendingPromiseKeepsAlive.vj`.
- `vj run tests/misc/testAsyncAwaitNodejsSemantics.vj`.

## Post-fix sustained profile and revised bottleneck

A separate 10-second Time Profiler capture was attached during the ordinary
ReleaseFast benchmark runner's populated `GET /api/posts` workload at 300,000
requests and concurrency 16. All 300,000 response bodies validated and the
server exited normally. The capture contained 10,478 ms of running samples on
the service owner thread. In this route-specific profile,
`js_promise_for_each_root_for_vm_impl` and its nested
`for_each_root_locked` accounted for 2 ms of inclusive sampled weight each.
The Promise root walk is therefore no longer a leading sampled cost in this
reproduction after the ownership fix. The compact profile summary and benchmark
output are retained under `raw/`.

The strongest remaining owner-thread signals are in object validation and
runtime feedback. `registered_object_contains` had 239 ms of self samples and
1,467 ms inclusive across callers. `vj_runtime_feedback_record_call` had 313
ms of self samples; `get_or_create_operation` had 247 ms. The top sampled mutex
frames were lock/unlock slow paths. Inclusive rows overlap, so these figures
must not be summed. This profile used one isolated async route; the earlier
mixed-route profile had different diagnostic instrumentation. Repeat the
profile on the ordinary mixed workload before treating the ranking as
representative of the broader server path. This profiled run has no Node
control, and artifact selection remains unverified, so its timing is not a
performance comparison.

### Relevant mature-runtime mechanisms

The hot feedback path currently resolves an operation through
`operation_slots`, a hash map keyed by bytecode offset, before mutating its
feedback record. V8 builds a per-function `FeedbackVector` with typed slots
described by `FeedbackVectorSpec`; the interpreter and inline caches use those
slots directly. CPython reserves a fixed-size inline cache beside each
specializable bytecode operation, so the hot instruction reads its own cache
instead of looking up a site by bytecode offset. Go's interface table performs
its common lookup with an atomic table-pointer load and no lock; the table lock
is taken only on a miss while a new entry is installed. See the primary
sources: [V8 `feedback-vector.h`](https://github.com/v8/v8/blob/main/src/objects/feedback-vector.h),
[CPython interpreter inline-cache design](https://github.com/python/cpython/blob/main/InternalDocs/interpreter.md#inline-cache-entries),
and [Go `runtime/iface.go`](https://github.com/golang/go/blob/master/src/runtime/iface.go).

The transferable design direction is to assign feedback storage to a
bytecode operation before execution, then update that local slot without a
hash-table lookup on every call. A precise VJ design still needs to define
artifact encoding, per-function memory cost, tier-up counters, concurrent
profile readers, invalidation, and source/compiler identity. Do not simply
remove observations or saturate counters until it is proved that tiering and
deoptimization remain correct.

Object validation has a different constraint. VJ currently checks GC pages
through a process-wide recursive mutex before consulting a per-page object
start bitmap; non-page allocations use a hash index under the same registry
lock. A lock-free read path would need a safe page-index representation and a
reclamation protocol for pages that GC can retire. V8 can use tagged heap
references plus isolate-owned heap metadata, while Go's lock-free interface
lookup is safe because table entries are immutable and old tables remain
reachable to its runtime GC. Neither rule can be copied without reconciling
VJ's exposed raw-pointer C ABI, concurrent VM ownership, and page teardown.
The next design checkpoint must map every `registered_object_contains` caller,
the thread on which it may execute, and the lifetime of each index/page before
choosing a read-mostly index or changing the `VjValue` object-reference
contract.

## Architecture requirements

The replacement design must satisfy these boundaries before implementation:

1. **Managed Promise ownership.** A reachable Promise object must keep its
   settled result, pending reactions, and other managed fields reachable.
   An unreachable settled Promise with no external owner must release its
   record during collection.
2. **External asynchronous ownership.** A pending task, Future subscription,
   response-sink completion, or reaction job must retain only the records and
   managed values needed until that operation settles or is cancelled.
   Completion must release that ownership exactly once.
3. **Root enumeration.** GC must enumerate owner-local external Promise roots
   and pending reaction jobs without scanning unrelated VMs or completed
   records. The mark callback must not run while holding a process-wide lock.
4. **Thread safety.** Worker threads may publish opaque completion state, but
   may not read, write, or mark managed VJ values. Managed result publication
   and owner-root mutation occur on the owning VM thread.
5. **Handle safety.** The stable C handle API must continue to reject stale,
   released, and foreign-owner handles without allowing handle reuse to alias
   another Promise. Any internal raw handle must have one explicit owner and a
   matching release transition.
6. **GC invariants.** Promise fields published to an already-reachable object
   must obey the existing write-barrier contract. Root-list insertion,
   removal, shutdown, cancellation, and callback races must fail closed and
   cannot lose a live result.
7. **Import/startup behavior.** Promise runtime initialization and GC-root
   registration must remain separate from application module startup and must
   not start I/O, listeners, or worker threads.

## Candidate structures

| Candidate | Benefit | Cost and limitation |
|---|---|---|
| Keep the process-global map and add a per-VM index | Avoids scanning records owned by other VMs | Does not fix one-record-per-request retention; still scans every completed record for the selected VM |
| Keep records external and maintain an owner-local active-root list | Scans pending external work only; preserves integer handles and native callbacks | Requires typed ownership states, safe unlinking, cancellation rules, and explicit visitation of managed result fields |
| Store Promise state directly in the managed Promise object | Ordinary GC traces results/reactions from reachability; removes a second lifetime system for language Promises | Requires redesigning the public-handle bridge and coordinating native completion with managed object lifetime |
| Hybrid managed object plus active external-root list | Separates language reachability from pending native work; makes the root set proportional to active work | Adds a clear boundary between managed record state and externally retained continuation state; ownership/transition proof is mandatory |

The hybrid model remains the leading direction for the broader GC boundary,
not an implementation decision for Promise representation. The unmatched
retain is now identified and the ownership contract has been repaired. The GC
root walk still requires an architectural change if it continues to scan every
settled Promise record.

## Required root-cause investigation

Before changing Promise or GC code:

1. Enumerate every creation, retain, wrap, callback retain, and release path
   for Promise handles in `src/runtime/js_promise.cpp`,
   `src/runtime/vj_native_promise.cpp`, `src/runtime/vj_native_runtime.cpp`,
   and `src/vm/vm_stdlib_promise.cpp`.
2. Attribute surviving records to their creation function and ownership
   category in a diagnostic-only run. Preserve handle generation identity so
   reused or stale handles cannot corrupt attribution.
3. Compare one async handler that returns without suspension, one handler with
   one `await`, one handler with multiple awaits, and a synchronous control.
   Assert that records return to baseline after wrappers become unreachable
   and two full collections run.
4. Identify whether the unmatched reference is owned by the managed wrapper,
   the task completion callback, the awaited Task conversion, a reaction
   subscriber, or a host/native bridge. Fix the canonical owner transition;
   do not insert a cleanup sweep that guesses record liveness.
5. After that ownership correction, remeasure the ordinary sustained profile.
   Estimate the root-walk cost separately from total GC cost. Continue with
   root-layout design only if the remaining measured cost warrants it.

## Correctness acceptance

- A Promise result containing a managed object remains live while its Promise
  wrapper is reachable and becomes collectible after the wrapper is
  unreachable and a full GC runs.
- Pending `then`, `catch`, `finally`, and await reactions retain closures and
  settlement values until the owner-loop job completes.
- Fulfillment, rejection, thenable assimilation, cancellation, and shutdown
  preserve Promise identity and owner-thread resume semantics.
- A raw C handle retained by an embedder keeps required state alive until the
  matching release; duplicate release and stale-handle use fail safely.
- Multiple VMs do not scan or mark each other's Promise roots.
- Worker completion never touches managed values off the owner thread.
- Generated ownership interleavings cover pending/settled Promise state,
  wrapper reachability, retain/release ordering, subscription cancellation,
  reaction dispatch, and VM destruction.
- VM and native Promise behavior remains equivalent for the supported public
  contract.

## Performance acceptance

Correctness comes first. For performance, use ordinary `vj run
vjblog/api.vj` and its ordinary selector. The profile and benchmark controls
must verify linked-artifact selection, listener readiness, full status/body
validation, concurrency 16, the populated fixture, keep-alive, and graceful
shutdown.

Run an interleaved, repeated ReleaseFast comparison with the ownership/root
change as the only runtime difference. Use short 3,000-request and sustained
100,000-request rounds. Report startup readiness, throughput, p95/p99 latency,
process CPU, RSS, GC count/time, and Promise record count separately. Diagnostics
and forced collections are excluded from timing rounds. Re-profile the same
sustained ordinary workload and show that the global settled-record walk has
been removed or bounded by active external work. No local root-count reduction
is accepted as end-to-end success unless the matched Node control also shows
the remaining VJ/Node gap and the ordinary path improves without semantic
changes.
