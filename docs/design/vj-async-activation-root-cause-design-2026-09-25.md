# VJ async activation: request-path root-cause design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-25
**Status:** design checkpoint plus diagnostic evidence and one directly related
Mid-tier teardown root-cause fix. The async activation redesign remains unimplemented.
**Scope:** compiler-created `async` functions and their interaction with Promise, task, VM continuation, GC, and event-loop ownership.

## Why this is the next design target

The current ordinary-path VJBlog workload remains materially behind the matched
Node control in request throughput. The latest diagnostic call stacks repeatedly
cross `native_promise_from_async_body`, owner activation, `vm_task_process_call`,
`vj_vm_call_value_impl`, and the VM execution loop. These are inclusive stacks;
they prove the path is exercised, not its exclusive CPU share. The current
profile separately identifies measurable GC, feedback, value-validation,
allocation, and lock work, so async activation is a high-scope candidate rather
than an established single cause.

This design target is narrower than a general Promise rewrite: it asks whether
VJ currently represents one language-level async activation simultaneously as
a language Promise, a task Promise/Future, and a task-call record, and whether
that composition creates avoidable per-call runtime work. The repository already has a `VjAsyncActivation` type; the design
problem is that it is currently only a small identity/counter record embedded
in `VjVMTaskCall`, while the actual continuation ownership remains with the
task wrapper.

## Current VJ call path, confirmed in source

Compiler lowering in `src/semantic/semantic_analyzer.cpp` emits the internal
`promise.fromAsyncBody` call. `native_promise_from_async_body` in
`src/vm/vm_stdlib_promise.cpp` then:

1. creates a JS Promise registry record;
2. submits the body through `vj_vm_task_submit_opts` with
   `owner_activation = true`;
3. allocates a completion-state record and binds the task Future to the JS
   Promise record;
4. registers a Future completion callback;
5. starts the activation on the owning VM and wraps the Promise handle as a
   language value.

The task submission in `src/vm/vm.cpp::vj_vm_task_submit_opts` creates a
`VjPromise` and `VjFuture`, allocates a `VjVMTaskCall`, registers it in
`runtime->live_calls`, copies arguments, installs returned-value roots, captures
native handles, acquires the response-sink capability, and links the call into
the ready queue under the task-runtime mutex. Owner activation avoids starting
the worker executor and the first queue/pump round trip, but it still creates
the task/Future/call ownership layer and then enters the generic VM call path.
The sampler's recurring stack through `vm_task_process_call` agrees with this
source path. A separate change that binds the task Future directly to the
language Promise already removes one duplicate await bridge, but does not
remove the parallel task Promise/Future representation itself.

There is already a shared `VjAsyncActivation` record in
`include/vj/runtime/vj_async_activation.hpp`. It contains only backend, owner,
resume-state identity, and suspend/resume/failure counters. `VjVMTaskCall`
embeds this record but separately owns the Promise, copied arguments, parked
values/frames, awaited Future/subscription, exception/defer state, response
sink, queue flags, and lifecycle status. The equivalent native-task record
also embeds the small activation record while retaining its own host/runtime
state. Therefore the architectural gap is **not absence of an activation
name/type**; it is that the activation contract does not own or define the
language continuation lifecycle, and the VM representation remains subordinate
to the generic task-call lifecycle.

Relevant ordinary-path records include the 500k instrumented VJ run and its
sample/JIT join in
`../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/promise-temp-release-jitmap-windowed-500k.json`
and `promise-temp-release-jitmap-windowed-500k-symbolized.json`. Their inclusive
frames show repeated routing and async activation. Do not interpret those frame
counts as self CPU or as proof that route dispatch is the dominant cost.

## Mature-runtime comparison

V8's async builtins use a `JSAsyncFunctionObject` to hold the function/context,
receiver, parameters/registers, continuation state, and completion Promise.
`AsyncFunctionEnter` allocates that activation and its Promise; `await` stores
the continuation on the activation. For an already-fulfilled native Promise,
V8 has a fast path that enqueues an `AsyncResumeTask` directly, skipping the
await context, reusable closures, Promise reaction-job allocation, and indirect
closure dispatch. This source evidence is in V8's
[`builtins-async-function-gen.cc`](https://github.com/v8/v8/blob/main/src/builtins/builtins-async-function-gen.cc),
especially `AsyncFunctionEnter`, `AsyncFunctionAwait`, and
`EnqueueAsyncResumeTask`.

The transferable mechanism is not “use fewer Promise objects” as a local
optimization. It is to make the suspended language activation itself the
runtime-owned continuation, with its result Promise attached, rather than
adapting that activation through a general-purpose task/Future subsystem. VJ
must still preserve Promise jobs, owner-loop resumption, cancellation, root
visibility, and `std.task` concurrency semantics.

## Proposed architectural direction

Redesign the existing `VjAsyncActivation` contract as the VM/event-loop-owned
language continuation; do not add a second parallel activation type. The
language activation has one language-visible completion Promise and owns the
suspended frame state, resume PC/mode, exception/result state, owner VM,
pending await registration, cancellation, and resource cleanup state. A
separate task/executor submission record may refer to an activation only when
actual background work or cross-thread completion is involved; ordinary async
function invocation must not require a general task submission record just to
start and suspend on the owner VM. The direct async path should:

1. create the activation and completion Promise as one logical operation;
2. execute on the current owner VM until completion or the first real
   suspension, matching the language's existing sync-start contract;
3. on suspension, attach the activation directly to the awaited Promise or
   external completion event, instead of creating a second task Future merely
   to transport its result;
4. enqueue one owner-loop resume job when the awaited value settles, preserving
   the required microtask order;
5. settle the same language Promise on return/throw and release activation
   roots exactly once.

`std.task` and worker-pool operations remain a separate abstraction for
explicitly concurrent/background work. Their executor, queue, cancellation,
and ownership-transfer semantics must not be weakened. If a language async
function awaits a task, the task's completion event wakes the owning async
activation; it does not turn every async function call into a task submission.
This is a runtime/compiler-wide path, not an HTTP or framework fast path.

## Correctness and ownership gates before implementation

The proposed activation must close these contracts before code changes:

- **Promise identity and semantics:** every async call returns a fresh Promise;
  sync prefix runs before return; return and thrown values settle/reject it;
  awaiting fulfilled values still resumes at the correct microtask checkpoint;
  thenables, nested awaits, rejection propagation, and cancellation preserve
  current language behavior.
- **Frame representation:** arguments, locals, open/closed upvalues, receiver,
  bytecode PC, deoptimization state, and exception state survive suspension and
  tier transitions without reconstructing an unrelated generic task call.
- **GC roots:** the activation, completion Promise, awaited value, result/error,
  and any native completion token are visited from one documented owner root.
  Unreachable settled activations and Promise results become collectible;
  callbacks cannot observe reclaimed values.
- **Thread ownership:** workers may complete native I/O but never access VJ
  values or VM frames. Completion is transferred to the owning VM before
  settling/resuming language state. VM shutdown/cancellation drains or rejects
  every pending activation deterministically.
- **Effects and API boundary:** C/FFI embedding retains explicit Promise/task
  ownership rules. This work must not make public C++ task internals part of the
  language contract or silently break the stable C ABI.
- **Tier integration:** baseline and Mid-tier entry, suspend, resume,
  deoptimization, feedback, stack traces, and error locations share the same
  activation identity and resume point.

The existing GC/write-barrier inventory remains relevant because an activation
may retain managed values across an asynchronous boundary. This design does not
authorize a moving collector or assume the activation roots are already
precise.

## Diagnostic evidence and teardown root cause (2026-09-25)

The environment-gated counters now produce a valid snapshot from the ordinary
default `vj run vjblog/api.vj` selection. A populated, single-route diagnostic
run completed 100 `/api/posts` requests with status and response-body validation
for all 100. It counted 302 owner async submissions/task-call records, 100
completions without suspension, and 202 suspend/resume pairs. Every submission
installed returned-value roots and acquired a response sink; each initial
activation was inserted into and then directly removed from the ready queue.
The count includes startup/readiness work, so it is not an exact per-request
allocation count. A populated 300-request mixed-route run likewise validated
300/300 response bodies and counted 802 task-call records (200 nonsuspending,
602 suspended/resumed). This supports measuring the generic task wrapper as a
real per-request cost; it does not establish its exclusive CPU share.

The same workloads exposed a teardown bug. With Mid-tier enabled, the 100-post
diagnostic run was force-killed after three seconds, with lifecycle logging
stopping at `vm.destroy.mid-tier`; with Mid-tier explicitly disabled, it
exited cleanly in 82 ms. Source inspection found that `mid_tier_destroy()` set
`stopping`, but the worker loop still drained every queued promotion before it
could exit. `mid_tier_cancel_queued()` already removed unpublished jobs safely
and was used by reset, but destruction omitted it. Destruction now cancels jobs
that have not started before joining the compiler worker; an in-progress job is
still joined, and its result is discarded with the VM. After this change, the
same traced 100-post run validated every response and exited cleanly in 1.27 s;
a 300-request mixed-route run validated every response and exited cleanly in
1.73 s. These are Debug diagnostic lifecycle measurements, not performance
benchmarks. They show that queued tier work caused the unbounded drain and that
the teardown fix works; they do not quantify any request-speed gain.

One earlier diagnostic attempt timed out because `VJ_VM_STATS_FILE` leaked into
schema provisioning. The benchmark harness now removes that setting from the
migration child environment; subsequent snapshots come from the measured API
process.

## Decision evidence and priority refresh (2026-09-25)

The structural excess is confirmed; the claim that it is the leading CPU root
is not. Diagnostic-only aggregation behind `VJ_VM_STATS_FILE` showed 802
general task-call records for a 300-request mixed-route workload (including
startup/readiness). This establishes that ordinary async calls create this
state, including calls that complete without suspending; it does not translate
those records into CPU cost.

A later uninstrumented 100k-request Time Profiler/JIT-map capture collected
6.676 seconds of owner-thread sample weight. `vm_task_process_call` had 29 ms
of self weight (about 0.43% of owner weight), while leading self costs included
managed-object registry validation (4.40%), runtime call-feedback recording
(3.68%), bytecode-offset feedback lookup (2.67%, overlapping the recorder),
tier invocation (2.22%), and allocation/free/marking work. These are self-frame
weights, not an attribution of all inclusive work below an async activation.
The activation path appears in call stacks, but there is not yet a sound
exclusive-cost total for the whole activation lifecycle. The separate Node
control profile mainly samples application handlers (`listPosts`, `health`,
and `metadata`), with Express router dispatch appearing rarely; this points to
VJ runtime overhead as a class of causes, not to this proposal as the proven
largest cause. See the current weighted profile and interpretation in
`docs/design/vj-startup-and-request-performance-root-cause-2026-09-25.md`.

The environment-gated counters still matter for lifecycle/correctness analysis,
but adding more per-request counters is not the next step unless a specific
measurement question requires them. Before changing activation ownership, a
matched profile or a counterbalanced ReleaseFast product-path A/B must isolate
the total activation lifecycle cost and show that the redesign improves the
ordinary path.

Then specify how the existing `VjAsyncActivation` grows into the owner of the
language continuation and how executor/task records refer to it without
duplicating Promise/Future state. Do not reuse `VjFunction::async_activation_count`
as an exact call count: it is a tier-feedback counter and can be incremented
both at async body invocation and when the continuation parks. The existing
per-activation suspend/resume counters disappear when their containing call
record is destroyed, so they cannot yet provide workload totals. Once the
diagnostic run succeeds, compare actual creation/suspend/resume ratios and add
the missing exact invocation/job counters only if the observed contract needs
them. Include all VM/native async contract tests before implementation.
Performance acceptance must use a counterbalanced
ReleaseFast comparison of ordinary `vj run vjblog/api.vj`, the populated
fixture, full status/body validation, and graceful shutdown. Measure 3k and
100k request windows, plus cold source and valid-image readiness separately;
capture trace/profile in separate diagnostic runs. Compare with both the
ordinary synchronous-SQLite Node control and its worker-thread scheduling
control, keeping their execution-model differences explicit. No performance
credit follows from fewer allocations, fewer records, or a source-level
similarity alone.

The existing Promise temporary-handle counterbalanced 100k comparison is a
useful warning: it validated every response but showed overlapping throughput,
CPU, and p95 ranges. Releasing orphaned ownership was required for correctness,
yet did not demonstrate a request-speed gain. The activation redesign must
therefore be judged by end-to-end results, not by object-count reductions.

## Current ReleaseFast activation and Promise-lifetime counts (2026-09-25)

### Future reference leak from queue identity probing (2026-09-26)

A 10,000-request populated-fixture run at concurrency 16 completed with all
10,000 response bodies validated and graceful shutdown. Its task diagnostics
recorded 26,668 owner activations and 53,322 ready-queue scan items. An
opt-in, source-location-tagged Future reference trace recorded 79,990
`promise_get_future_impl` retains for owner-hook Futures: 26,668 from task
submission and exactly 53,322 from other calls. The latter count matches the
queue scan counter exactly. After two forced full collections, 26,668
owner-hook Futures remained with a summed reference count of 53,322; all other
observed Future retain/release categories paired exactly. These diagnostics
are lifecycle evidence and are not performance measurements.

The matching call site is the identity comparison in
`vj_vm_task_start_owner_activation()`. For each candidate in the ready queue,
it calls `vj_promise_get_future(candidate->promise)` and compares the result
with the target Future. `vj_promise_get_future()` returns an acquired reference,
but this comparison neither releases nor transfers that reference. The
unreleased acquisition for every inspected queue item explains the surviving
Future references and prevents their final owner and payload release hooks
from running. This is a confirmed ownership bug, not evidence that Future
references are inherently retained by the activation architecture.

The implementation decision is to compare the candidate Promise's owned
`future` pointer directly with the target pointer. The candidate Promise stays
alive in its queued task record for the duration of the comparison, so the
borrowed identity is valid under the queue mutex and requires no new reference.
The queue search itself remains unchanged: current measurements show 53,322
inspected items for 26,668 activations, and do not establish that replacing the
queue algorithm is needed. Acceptance requires focused owner-activation tests
and a repeat of the same full request workload proving that all transient
Future references reach final release, Promise result roots are released after
completion, every response remains valid, and shutdown remains graceful. A
separate uninstrumented counterbalanced benchmark is required to determine
whether eliminating the reference churn improves product-path performance.

The implementation was applied and verified on 2026-09-26. The VM suite
passed 435/435 tests. After rebuilding ReleaseFast, the same 10,000-request
diagnostic workload validated all responses and shut down gracefully. Its
queue scan count remained 53,322, while `promise_get_future_impl` retains fell
from 79,990 to 36,669, a reduction of exactly 53,322. All 26,668 task Future
owner-release callbacks ran, all 13,334 Future result-root release callbacks
matched their roots, and the post-collection snapshot contained zero returned
Promise roots and zero Future result roots. Every traced Future lifetime ended
at reference count zero. This confirms the queue identity probe was the source
of the retained references. The instrumented run reported about 5,025 requests
per second, but that number is invalid for performance comparison because the
trace and forced-collection diagnostics were enabled. An ordinary, uninstrumented
counterbalanced VJ-versus-Node benchmark remains necessary before claiming a
speedup.

### Ordinary-path comparison after the reference fix (2026-09-26)

Three counterbalanced pairs compared the ordinary default VJBlog lane
(`vj run app.vj`) with the Node-equivalent Express lane. Each run processed
50,000 requests at concurrency 16 against the populated fixture, used the same
mixed `/health`, `/api/posts`, and `/api/metadata` workload, validated all
50,000 response bodies, and shut down gracefully. Pair order was VJ/Node,
Node/VJ, then VJ/Node. Node used synchronous SQLite, the documented
product-level control. Neither runtime used diagnostic tracing or forced GC.

| Runtime | Throughput, requests/second | Process CPU time | p95 latency | Ready time |
|---|---:|---:|---:|---:|
| VJ default, median of 3 | 10,688.6 | 6,960 ms | 2.059 ms | 33.3 ms |
| Node synchronous SQLite, median of 3 | 23,177.5 | 2,340 ms | 1.224 ms | 59.1 ms |

The VJ throughput median was 46.1% of Node's (Node was 2.17 times faster).
VJ's process CPU time was about 2.98 times Node's. VJ readiness samples were
31.3, 33.3, and 389.7 ms; the first sample differed sharply from the later
two. Benchmark metadata marks VJ artifact selection and cache mode
`unverified`, so these readiness observations do not prove startup-image
selection or a cold/warm startup result. The work removed a confirmed lifetime
bug, but there is no counterbalanced pre-change baseline that attributes any
performance movement to this fix. The broad performance goal remains unmet.

The next optimization decision must use a fresh uninstrumented CPU profile of
this fixed build under the same mixed workload, paired with a Node profile.
Existing profile evidence from 2026-09-25 put managed-object registry
validation, runtime call-feedback recording, and bytecode-offset feedback
lookup among the leading VJ self-costs, but those shares must be remeasured
before selecting the next change. The queue-scan counter remained at 53,322
items for 26,668 activations; the identity comparison no longer acquires
references, and present evidence does not justify replacing the queue itself.

The rebuilt ReleaseFast binary completed a populated-fixture 100,000-request
mixed-route run at concurrency 16, validating all response bodies and graceful
shutdown. The ordinary-default benchmark median across five rounds was
10,455 req/s. In a separate one-round diagnostic run, VM counters recorded
266,668 task-call allocations/submissions, 266,668 completions, 200,002
suspend/resume pairs, 66,666 completions without suspension, 466,670 ready-queue
insertions, and 515,271 queue-scan items. This is 2.67 task-call records per
request including startup/readiness work. It proves the generic task-call
lifecycle is heavily exercised; it does not measure its exclusive CPU cost.

Three isolated 30,000-request diagnostic runs sharpen the activation shape:

| Endpoint | Task calls | Calls without suspension | Suspend/resume pairs | Queue-scan items per request | Promise records after two forced full collections |
|---|---:|---:|---:|---:|---:|
| `/health` | 60,002 | 0 | 60,002 | 3.62 | 30,001, all with one reference |
| `/api/posts` | 90,002 | 30,000 | 60,002 | 5.26 | 60,001, including 30,000 with two references |
| `/api/metadata` | 90,002 | 30,000 | 60,002 | 5.95 | 60,001, including 30,000 with two references |

Each isolated run validated all response bodies. Their single-round throughput
was 11,041 req/s for health, 9,969 for posts, and 9,868 for metadata; these
diagnostic rounds are not a counterbalanced endpoint comparison. The similar
throughput range is consistent with a shared runtime cost, but does not prove
the activation records are that cost. The queue-scan counts are bounded and
small relative to task submissions; this evidence does not justify a queue
rewrite.

After the forced collections, all retained Promise records were fulfilled and
had no pending reactions, settlement subscribers, native-Future bindings, or
owned results. The 100k snapshot contains 166,667 `js_promise` heap objects and
166,667 Promise registry records after collection. The registry reports
100,001 records with one reference and 66,666 with two references. This
one-to-one count is consistent with a wrapper per live record, but does not
identify why those wrapper objects remain reachable or who owns each extra
handle reference. It is not evidence by itself of a leak.

Source tracing narrows the unanswered liveness question. `vm_mark_object`
treats `VJ_OBJ_JS_PROMISE` as a leaf, while `for_each_root_locked` independently
marks every settled record's `result_bits` and every reaction callback. Thus a
record can keep its result graph alive even when no language Promise wrapper
reaches that record. The inverse edge is absent: the Promise registry does not
directly mark the wrapper object. Consequently, registry-rooting settled
results alone cannot explain why all 166,667 wrapper objects survived the two
forced collections. The next ownership investigation must find the actual
managed-root path to those wrappers and separately attribute the 66,666 extra
handle references. Do not treat the registry's result roots as wrapper owners
or release references based only on aggregate counts.

### Diagnostic step before any ownership change

First expose direct Promise-wrapper counts for the existing VM root families:
operand stack, globals, returned-value roots, completed Future-result roots,
and live/parked async-call values. This is a diagnostic snapshot only, emitted
with the existing explicit VM-stats opt-in. It does not alter marking, handle
reference counts, Promise semantics, or the normal execution path. Counts are
reported separately for each category because duplicate direct roots may
exist. A direct-root count is not a complete reachability proof: a global,
stack value, or returned object can reach a Promise wrapper transitively. If
the direct counters leave the surviving population unexplained, the next
diagnostic must instrument first-mark provenance through the managed object
graph. Do not infer a missing owner from zero direct counts.

The snapshot must be taken on the VM owner thread after the workload completes
and after the forced full collections, so the observed lists correspond to
the same state as the Promise-record census. Keep timing runs free of the
diagnostic setting. Acceptance for this investigation is an explained count
for wrappers and each extra handle reference, not a lower object count or a
performance claim.

### Initial hypothesis: returned-value root is not transferred into the interpreter

A new ordinary-default VJBlog run at 10,000 mixed requests, concurrency 16,
used the populated fixture, validated all response bodies, and shut down
gracefully. After forced full collections it retained 16,667 Promise wrappers
and records. The direct-root census found 16,667 Promise values in
`vm->returned_roots`, 6,666 duplicate/direct Promise values in completed
Future-result roots, and zero in stack, globals, live-call values, parked
values, or deferred releases. This census is diagnostic, not timed; artifact
selection for this round remains unverified.

The ordinary async route dispatch chain reaches a returned-root ownership gap
in the interpreter path. `stdlib/std/dispatch.vj::call2Value` invokes
`_call_fn2_value`; `native_call_value` in `src/vm/vm_stdlib_dispatch.cpp` calls
`vj_vm_call_value` and returns its result as a native return value.
`vj_vm_call_value` roots managed results for its caller. The interpreter's
`call_native` then pushes that native result with `vj_stack_push`, which does
not transfer or release the returned-value root. The value remains on the VM
stack as a second owner, but the external-root table keeps another owner entry
until VM destruction. However, the census alone did not prove that this path
produced the retained wrapper roots. Subsequent measurement after fixing the
interpreter boundary did not show the expected reduction, so the initial
service-level causal conclusion was too strong.

The general ownership rule remains: when a VM-owned managed return value
crosses from a re-entrant C++ call into an interpreter stack slot, that boundary
must use `vj_vm_push`, which installs the stack owner and releases one matching
returned-value root only after a successful push. A failed push must preserve
the external root and report out-of-memory. This fixes the common ownership
handoff in this path; it is not a route-specific optimization. Audit other host
call sites of `vj_vm_call_value` separately: callers that consume or discard a managed
result must release the corresponding returned-value root, while callers that
publish it externally must retain/transfer it according to that API's owner
contract.

The remaining 6,666 extra Promise handle references are not explained by the
root census. The direct Future-result roots happen to have the same count, but
they are different ownership mechanisms; correlation is not proof that a
Future owns those handle references. Keep that sub-question open until the
retain/release call sites are individually attributed.

The relevant evidence is the 100k activation snapshot (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-populated-100k-vm-stats-20260925.json`),
its forced-GC ownership probe (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-default-populated-100k-force-gc-vm-stats-20260925.json`),
and the per-endpoint counter snapshots (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-health-30k-vm-stats-20260925.json`),
`/api/posts` (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-posts-30k-vm-stats-20260925.json`),
and `/api/metadata` (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/current-metadata-30k-vm-stats-20260925.json`).

These measurements promote activation and Promise ownership to a necessary
design investigation alongside GC, while leaving their performance ranking
open. Before implementation, trace the actual VM root path for surviving
wrappers, attribute the single-reference and double-reference records to
specific acquire/release sites, map endpoint invocations to their source-level
async functions, and distinguish the language Promise from the task Future at
every suspend/resume edge. Then obtain an ordinary-path, JIT-range-mapped
exclusive CPU profile and a counterbalanced product A/B. The activation
proposal remains unimplemented and receives no performance credit.

## Decision

Keep this as a correctness-oriented architecture proposal, but demote it from
the leading performance root until its whole-lifecycle CPU cost is isolated.
The next design priority is the currently measured common runtime work:
managed-value trust/ownership checks and GC traversal, followed by feedback
site lookup/update. Do not immediately replace `vj_vm_task_submit_opts`, add a
specialized async route path, or globally disable tiers/feedback. If matched
evidence later shows the activation boundary is material, design one
compiler/runtime-owned activation lifecycle that preserves Promise semantics,
GC roots, cancellation, owner-loop resumption, and the explicit background-task
API; then verify it on ordinary product-path benchmarks.

### Follow-up: the returned-root hypothesis is not validated as the workload cause

The generic interpreter ownership handoff was changed from raw stack insertion to
`vj_vm_push`, and a focused re-entrant native-call regression now passes. That
establishes the handoff behavior for the tested API shape. It does not establish
that this path caused the HTTP workload's retained Promise population.

A repeated 10,000-request ordinary-default run completed all 10,000 response
body checks and shut down gracefully. Its post-GC census still showed 16,636
Promise wrappers, 16,636 Promise values in returned-value roots, and 6,666 in
completed Future-result roots. The earlier run showed 16,667 returned roots.
That small difference is not causal evidence; workload lifecycle variance can
explain it. The ownership change therefore has no demonstrated reduction in
retained Promise roots under this workload, and no performance improvement is
claimed. The single-round timing difference (8,468 versus 9,239 requests per
second) is not a valid A/B result and must not be credited.

The corrected conclusion is that returned-value roots are the immediate
retention path, but the specific native-to-interpreter handoff is not yet shown
to be the owner of those roots. Trace each returned-root insertion to its
producer and matching release on the ordinary async route path, then attribute
the independent Future-result roots and Promise-handle references. Keep the
interpreter ownership correction only as a separately tested API-boundary fix;
do not present it as the HTTP retention root-cause fix until an equivalent
before/after census proves that causal link.

Evidence: post-change 10k benchmark (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/promise-root-census-after-10k-benchmark-20260925.json`), post-change VM root census (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/promise-root-census-after-10k-vm-stats-20260925.json`).
