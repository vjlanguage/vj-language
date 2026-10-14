# Request-stage attribution for the ordinary VJ listener

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Partial diagnostic implementation. No product performance benefit is claimed.

## Decision to be made

The current mixed VJBlog workload uses ordinary `vj run vjblog/api.vj`, selects the integrated native listener in a separate selector diagnostic, and saturates near 10,000 requests per second by concurrency four. Three matched pairs at concurrency one already show about 1.9 times the Node control's process CPU per validated response. The [current measurement record](../research/evidence/vj-current-mixed-baseline-2026-09-26/README.md) contains the exact conditions, results, and source-identity limit. CPU samples show several VM/runtime costs but do not partition one request into transport, managed execution, database work, and completion stages.

The next architecture decision is whether to redesign the owner-side call/value boundary, database execution ownership, or completion scheduling first. The attribution mechanism must answer that question on the ordinary integrated listener without changing request semantics. It must not become a benchmark-specific execution path.

## Updated architecture finding (2026-09-27)

The ordinary VJ integrated-listener path constructs one
`NativeIntegratedHttpContext` and executes request callbacks serially on its VM
owner loop. The `worker_count` argument does not create integrated VM owners.
The legacy worker branch caps the count and rejects values above one because it
cannot safely share one runtime across threads. This is an explicit ownership
boundary, not a hidden thread-pool tuning issue.

The Node control in
`benchmarks/http/nodeVjblogExpressEquivalentServer.mjs` also has one HTTP
event-loop thread. Its optional eight-worker pool is for SQLite operations; it
does not run Express handlers on eight JavaScript workers. Thus the VJ scaling
plateau does not, on its own, prove that adding VM-owner threads is the right
fix. The same-binary benchmark does establish a larger per-response CPU cost:
at concurrency four VJ used a median 0.132 ms CPU per validated response
versus Node's 0.0598 ms, and at concurrency sixteen VJ throughput remained
about 10.4k requests/s while Node reached about 39.2k. The sampled VJ database
workers were mostly waiting, but they also received fewer operations because
the VJ owner completed fewer requests. These observations prioritize owner
work attribution; they do not yet apportion the CPU gap among VM calls, request
materialization, response construction, task activation, and database
completion.

### Mature-runtime mechanisms and the VJ boundary

- Node's HTTP `Server` runs on its event loop, while worker threads are intended
  for CPU-intensive work and should be pooled rather than created per task.
  Node's `cluster` distributes connections across independent processes and
  warns that in-memory session data is not shared. The current benchmark uses
  neither HTTP clusters nor multiple JavaScript request workers; it uses
  database workers. VJ should therefore measure and reduce owner CPU before
  adopting process-style HTTP sharding.
- A V8 `Isolate` owns its heap. This supports parallel execution through
  independent isolates rather than simultaneous access to one mutable heap.
  VJ should preserve the same rule for `VjVM`, `VjValue`, GC roots, and tier
  state. If evidence later justifies multiple request owners, the candidate is
  one VM and event loop per owner with immutable startup artifacts shared and
  cross-owner messages carrying owned bytes/scalars, never raw VM values.
- Go's `net/http` starts a service goroutine per accepted connection, and its
  scheduler distributes runnable work through per-P queues. This model is
  useful for identifying where concurrency is scheduled, but copying it
  directly would require a shareable or isolated VM state model that VJ does
  not currently expose.
- Rust's `Send`/`Sync` rules distinguish values that may move between threads
  from values that may be shared concurrently. Swift actors similarly keep
  mutable state within one isolation domain and require asynchronous crossing
  between domains. VJ's current C++ types do not enforce these rules at compile
  time, so any future worker design must encode owner identity in private
  interfaces and exchange only immutable, explicitly owned records.

The transferable design rule is **one mutable VM heap, one owner at a time**.
Parallelism may later come from multiple isolated VM owners, but it must not be
introduced by calling into the existing VM concurrently or by passing its
managed values through a shared queue. Such a redesign would also need an
explicit contract for application globals, startup side effects, databases,
shutdown, and memory multiplication. It is not selected by the current
benchmark evidence.

Primary sources: [Node event-loop guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop), [Node worker threads](https://nodejs.org/api/worker_threads.html), [Node cluster](https://nodejs.org/api/cluster.html), [V8 embedding and isolate ownership](https://v8.dev/docs/embed), [Go HTTP server](https://go.dev/src/net/http/server.go), [Go scheduler](https://go.dev/src/runtime/proc.go), [Rust `Send` and `Sync`](https://doc.rust-lang.org/nomicon/send-and-sync.html), and [Swift actors](https://docs.swift.org/main/documentation/swift/actor/).

**Design decision:** keep the VM owner model unchanged until the request-stage
measurement identifies the share of owner CPU and the DB-worker/completion
cost under the same ordinary workload. The next implementation is the bounded
owner/worker attribution facility specified below; it will replace per-event
formatted timing as the source for this decision. Multi-owner execution remains
a separate design option with an isolated-VM contract and must earn its place
through an ordinary-path counterfactual.

## Implementation slice 1 (2026-09-27)

The first code slice replaces the per-request dynamically growing sample map
with 256 fixed diagnostic slots and deterministic 1-in-64 sampling. A full slot
set records a drop and never delays or fails a request. Sampling is gated by
`VJ_HTTP_PROFILE` or the low-noise `VJ_HTTP_STAGE_PROFILE`; it is not a runtime
execution mode and receives no product performance credit.

The initial ordinary-listener verification exposed a missing terminal event:
some integrated routes commit through `VjHttpResponseSink` and bypass the
legacy reply instrumentation. The sink's borrowed and owned commit callbacks
now close sampled records after transport submission, while the older reply
call site no longer records the same integrated response a second time. A
normal `vj run` selected a linked image and the integrated-native listener. A
70-request `/health` run plus its readiness request reported 71 requests seen,
one completed sample, and zero slot drops.

This slice only bounds request timing storage and connects the integrated
response terminal boundary. The profile now aggregates event counters, sampled stage durations, and the latest request-scope snapshot with relaxed atomics, avoiding a process-wide event mutex. It still reports averages and maxima rather than latency histograms, does not correlate database operation IDs to requests, and cannot yet distinguish transport readiness from callback entry on the integrated path. The atomic counters can still contend on their cache lines, so this change is not an overhead measurement or a product speedup claim. Those gaps
remain open and prevent using its phase output to select an owner/worker
redesign. The sampled duration is diagnostic wall time, not process CPU.

## Rejected hypothesis: owner-local GC membership index

A sampled profile showed registry and mutex frames, but not enough exclusive CPU
evidence to rank them as the request bottleneck. A trial owner-local page index
short-circuited the established process-wide membership check; VM tier tests
then rejected managed callables as invalid. The trial was removed before any
performance benchmark. The existing global registry remains the validated
source of membership and ownership truth. Reconsider this area only after a
correct ownership proof covers every managed allocation shape and a focused
profile shows material CPU cost.

## Existing ownership and measurement failures

- [`native_integrated_http_request_callback`](../../src/runtime/vj_native_net.cpp) receives a transport-owned request on the fixed VM owner thread. Its `NativeIntegratedResponseLifetime` may outlive the callback while an async handler is suspended. The response commit callback can run after the request's borrowed slices are gone.
- [`native_db_async_i64_pair_query_work`](../../src/runtime/vj_native_db.cpp) runs on an executor worker. Its context owns the query, pool reference, result, and existing timestamps. [`native_db_async_i64_pair_query_after`](../../src/runtime/vj_native_db.cpp) returns completion to the owner boundary.
- [`native_net_server_run_native_workers_impl`](../../src/runtime/vj_native_net.cpp) owns the integrated transport batch and the VM/native task checkpoints. Measuring only callback time would miss deferred response work and owner-loop delay.
- Before the atomic-counter change, `VJ_HTTP_PROFILE` serialized event counters through a process-wide mutex and some DB timing used per-event formatted output. HTTP event aggregation no longer takes that mutex; DB timing output remains separately instrumented. Long startup traces also emit a request-complete event for every request. These diagnostic lanes still need an overhead comparison before their timings can select a redesign.

## Event and ownership model

Use one monotonically increasing **request sequence within a listener generation** and a separate monotonically increasing **operation sequence within a VM owner generation**. An identifier is diagnostic metadata, never a resource handle or correctness key. The pair `(generation, sequence)` prevents confusion after listener restart or VM replacement. An async operation may have no HTTP request; its request identifier is then absent, not guessed from thread-local state.

The owner allocates a bounded diagnostic slot only for a deterministic sample, selected by a stable hash of the request sequence and a configured power-of-two rate. The slot is embedded in or owned by the existing response lifetime; it cannot hold borrowed request slices, managed `VjValue` pointers, or VM roots. It records numeric timestamps, stage flags, and operation identifiers only. The worker's existing work context carries a copied diagnostic token and its own numeric timestamps. The worker never dereferences the response lifetime or mutates owner counters. Completion transfers a small immutable record to the owner, which checks listener generation before merging it. A late completion after cancellation is counted as late or discarded; it cannot resurrect a freed slot.

The following boundaries must be measured separately:

| Boundary | Recording owner | Meaning |
|---|---|---|
| Transport event ready and callback entry | Listener owner | Incoming work admitted from libuv; distinguish idle poll time from active request work. |
| Request frame ready, handler entry, handler return or suspend | Listener owner | Framing and immediate managed work. A suspended handler is not treated as completed. |
| Async operation submitted and executor work started | Owner, then worker | Queue delay and queue depth. |
| Connection acquired, statement prepared, SQLite execution and materialization complete | Worker | Pool wait, preparation, database CPU, and result materialization as distinct intervals. |
| Worker completion published and owner completion consumed | Worker, then owner | Cross-thread handoff delay. |
| Continuation runnable, dequeued, resumed, response committed | Listener owner | Ready-queue delay, VM resume work, and final response work. |

Not every route uses every stage. Absent stages remain absent in the record; they are never reported as zero duration. Multiple database operations under one request use separate operation identifiers and aggregate both per-operation distributions and per-request operation counts. Completion and cancellation paths must emit exactly one terminal request outcome. Failed submission, pool acquisition, query execution, response commit, and shutdown each have a distinct outcome counter.

## Data structures and cost limit

Keep exact event counts, failures, cancellations, queue high-water marks, and sampled-operation drops. Use fixed-size logarithmic histograms for latency distributions and per-thread additive counters for work totals. Each worker writes to its own cache-line-separated counter block; the owner writes to its own block. Merge only after worker quiescence during listener shutdown or at an explicit read-only snapshot barrier. The ordinary disabled path must contain no clock call, allocation, formatting, or global lock attributable to this facility.

Sampled requests may use a bounded ring of fixed-size slots. Ring exhaustion increments a drop counter and leaves the request untraced. It must not delay, fail, or alter the request. A sample rate such as 1/1024 is a starting configuration, not an accepted overhead claim; measure it. Cross-thread timestamps use the same monotonic clock domain and are converted to elapsed durations only after both endpoints exist. Wall time, CPU time, and queue wait are labeled separately and never added as if they were disjoint process CPU.

One compact report is written after normal drain and worker join. It includes schema version, executable identity, runtime mode, sample rate, request and operation counts, overflow counts, stage histograms, owner/worker aggregates, and shutdown outcome. A partial shutdown may write a report marked incomplete; it cannot be treated as performance evidence. The report is diagnostic output and must not feed tiering, cache validation, or runtime correctness.

## Failure, migration, and acceptance

Replace the hot-path parts of `VJ_HTTP_PROFILE` with this common attribution facility rather than keeping two competing request profilers. Existing detailed traces may remain as explicit debugging tools, but benchmark scripts must not turn them on for timed comparisons. The integrated native listener is the first implementation because it is the measured ordinary selector. The VM-owner fallback and any native-only entry must either use the same event contract or state explicitly which stages are unavailable; do not synthesize phases from another execution model.

Implementation order: define the diagnostic schema and ownership types; wire listener generation and request terminal outcomes; wire generic async submission/publication/owner-consumption boundaries; add database-specific worker intervals; retire duplicate per-request profile formatting; then add report generation. Every step must preserve fixed VM ownership, borrowed-slice lifetimes, cancellation, late completion, and graceful shutdown. No worker may access managed values or VM roots for profiling.

Acceptance requires focused correctness coverage for completed, failed, cancelled, late, multi-operation, listener-restart, and shutdown paths, followed by a populated ordinary-path diagnostic run that validates every response. Compare diagnostics-disabled and sampled runs in alternating order with the same build, fixture, concurrency, requests, and response checks. If sampling changes throughput, CPU per response, or p95 beyond the existing run spread, reduce the rate or measurement work before using its phase data. Profiled timings never receive product speedup credit. A selected redesign must then pass its own correctness tests and a separate uninstrumented, counterbalanced product A/B.

### Source-verified limitation and corrected profile boundaries (2026-09-27)

The integrated callback previously started its sample after callback entry and
passed that same instant as the poll start, making the reported ingress interval
effectively zero. The owner loop has the real `native_net_server_poll` call
boundary, so the sample now begins before that poll and records request dequeue
after it returns, before managed dispatch. The follow-up nonblocking poll uses
the same boundary. The diagnostic output names these intervals
`owner_poll_wait_avg_ms`, `dequeue_to_commit_avg_ms`,
`transport_submit_avg_ms`, and `poll_start_to_submit_avg_ms`.

`owner_poll_wait` includes time waiting for the poll to return, including idle
wait; it is not socket-arrival latency. The backend currently exposes a dequeued
request rather than its precise libuv socket-ready timestamp, so true transport
readiness remains unavailable. `dequeue_to_commit` is elapsed wall time from
request dequeue until just before response transport submission. A suspended
async handler makes this include worker queueing, database work, and time
waiting for owner resumption; it is not dispatch CPU. `transport_submit` is the
transport-writer call interval. These durations overlap owner-loop phase totals
and cannot be added to estimate owner or worker CPU.

Requests drained synchronously while registering the integrated callback do
not pass through the owner poll loop and are not represented by these samples.
The sustained ordinary workload begins after application readiness and is
served through the owner poll loop; startup-arrival coverage remains a separate
gap. Existing request-scoped Instruments samples remain process and thread CPU
evidence, but their inclusive stacks do not assign CPU to one request stage.
This boundary correction improves diagnostic meaning only; it is not a
performance improvement or a completed attribution facility.

### Warm-image event wiring correction (2026-09-27)

The first low-noise stage-profile attempt on a warm linked image emitted no
summary even though the launcher selected the linked image, the server
inherited the setting, and response checks succeeded. Source inspection showed
that the VM owner-loop poll and reply events were not connected to the native
profile provider retained by the final executable. The correction adds one
version-neutral event entry point, wires the VM owner poll and successful reply
boundaries to it, and force-retains that provider symbol in both the compiler
executable and `vj-server`.

Verification used ordinary `vj run vjblog/api.vj` with a previously published
linked image, 10,000 populated-fixture requests across `/health`, `/api/posts`,
and `/api/metadata`, concurrency four, and the existing per-response status,
body, and header oracle. The shutdown report selected `linked-image`, observed
10,004 requests including readiness and warmup, closed 156 sampled records at
the reported 1-in-64 rate, and recorded zero sample drops. This verifies event
activation and terminal closure on the warm product path; it does not prove
that every failure or cancellation path closes a record.

Three alternating diagnostics-off/on pairs used the same warm linked image,
10,000 responses, concurrency four, and full response oracle. VJ diagnostics
off/on medians were 7,967/8,336 requests per second, 0.244/0.234 process CPU ms
per response, and 0.880/0.833 ms p95. The paired direction changed across
order: the first pair favored diagnostics off, while the next two did not.
Observed run-to-run ranges overlapped, so this small experiment detects no
stable overhead outside the current run spread; it is not proof of zero
overhead. The six measured values are retained in
`stage-profile-overhead-3x10000.json` (unavailable retained target: `../research/evidence/vjblog-current-performance-2026-09-27/raw/ordinary-path-refresh/stage-profile-overhead-3x10000.json`).

The populated report closes only the sampler activation gap. Its intervals are
elapsed wall time, not exclusive CPU, and the current event contract has no
database worker execution interval or owner CPU attribution. It cannot yet
select a runtime redesign. Do not infer that the poll-to-submit duration is
CPU consumed by one request, because async work and other owner activity can
overlap that interval.

The remaining implementation must separately record async submit/worker
execution/completion publication, owner dequeue/resume segments that outlive
the request dispatch turn, and response transport submission. CPU work and
wall-clock waiting need distinct fields. An absent event stays absent; no
timestamp may be synthesized from callback entry or unrelated thread-local
request context.

## Owner CPU attribution contract (2026-09-27)

### Measurement source

Use the current owner thread's CPU clock for owner execution segments. Linux
provides `CLOCK_THREAD_CPUTIME_ID` through `clock_gettime`; it measures user
and system CPU consumed by the calling thread. Darwin does not advertise the
POSIX thread-CPU-time option in its SDK (`_POSIX_THREAD_CPUTIME` is `-1`), so
the macOS implementation must use the Mach `THREAD_BASIC_INFO` user and system
times. Apple XNU documents `THREAD_BASIC_INFO` as a per-thread time source with
microsecond precision. These are platform mechanisms for the same measurement
contract; VJ must report the clock source and its resolution with the sample.
Unsupported platforms report owner CPU as unavailable. They must not substitute
process CPU or wall time.

Primary sources: [Open Group POSIX clock rationale](https://pubs.opengroup.org/onlinepubs/9799919799/xrat/V4_xsh_chap01.html), [Linux `clock_gettime` CPU clocks](https://man7.org/linux/man-pages/man2/clock_getres.2.html), [Apple XNU thread-time observability](https://github.com/apple-oss-distributions/xnu/blob/main/doc/observability/recount.md), and [Apple XNU thread accounting](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/kern/bsd_kern.c). Node's event loop and worker pool likewise need separate CPU accounting because worker execution is not owner-loop execution; VJ adopts the accounting boundary, not Node's JavaScript implementation.

### Ownership and segment boundaries

- The request's `(server_id, connection_id)` is the owner-side identity.
  Integrated callbacks obtain it from `VjHttpResponseSink`; the ordinary
  warm linked-image VM-owner poll path obtains it from the validated request
  frame. Profiling stores numeric identity only; it never retains a sink
  pointer, managed value, or borrowed request slice.
- Start one owner CPU segment around each integrated request callback and the
  direct dispatch plus owner checkpoint of each VM-owner request frame. A
  `vm_task_process_call` scope additionally covers initial or resumed
  activations when that task retains its response sink. `vm_task_resume_await`
  never times the worker's wait as owner CPU. Continuations that do not retain
  a sink and resume after the request dispatch turn remain unattributed until
  their numeric request identity is explicitly carried by the task.
- Segments are exclusive on the owner thread. A nested segment for the same
  request increases scope depth and is charged once. A nested segment for a
  different request pauses the parent, charges the child to its own sampled
  record when present, then resumes the parent clock. No interval is added to
  two requests.
- A response commit may happen inside an active VM segment. The terminal
  callback flushes that segment's elapsed owner CPU into the sample before
  closing it. Later scope unwinding cannot reopen or add CPU to a closed sample.
  Failed commit, cancellation, and shutdown close with an explicit outcome;
  they are never counted as successful completed samples.
- Sampling stays deterministic and bounded. Unsampled requests do not call a
  CPU clock. A sampled request with no matching sink identity reports that
  owner CPU is absent instead of guessing from a thread-local current request.
- Worker CPU and queue delay remain separate future fields. This slice does
  not claim to attribute database CPU to a request because the existing worker
  contexts do not yet carry a validated request/operation token.

### Correctness and cost gates

Add tests for nested same-request scopes, nested different-request scopes,
await suspend/resume, commit from inside a segment, commit after a segment,
failed commit, cancellation, slot exhaustion, and unsupported CPU clocks.
Assert that exclusive segment totals never exceed the owner thread CPU delta
for the enclosing measurement window, that a suspended request accumulates no
CPU while parked, and that each terminal record closes once. The diagnostics-
disabled path must not read the CPU clock, allocate, format, or take a profiler
lock. Compare diagnostics on and off in alternating full-workload runs before
using phase ratios. CPU samples are explanatory evidence and never receive
product speedup credit.

The verified implementation covers owner CPU on both the integrated listener
callback and the ordinary warm linked-image VM-owner dispatch/checkpoint. A
10,000-response warm linked-image run selected `linked-image`, passed every
response contract, and recorded 156 sampled owner CPU records at 1/64 sampling,
with zero clock failures, scope errors, or dropped samples. The measured mean
was 0.112 ms of owner-thread CPU per sampled response. This confirms the
attribution path is active; it does not prove that every continuation or
failure path is attributed, and the diagnostic run is not performance evidence.
The complete run, including ordinary-path artifact selection and response
validation fields, is retained in
`owner-cpu-warm-linked-image-verification.json` (unavailable retained target: `../research/evidence/vjblog-current-performance-2026-09-27/raw/ordinary-path-refresh/owner-cpu-warm-linked-image-verification.json`).
The implementation does not attempt request-correlated database worker CPU,
route-local exclusive CPU, or a runtime optimization. Those require their own
operation ownership contract and separate verification.

### Dispatch/checkpoint CPU split (2026-09-27)

The diagnostic contract now records three non-overlapping subsegments for the
ordinary warm linked-image VM-owner path: request-frame/value materialization,
handler/framework dispatch, and the owner checkpoint. The total owner scope
starts before request-frame construction, after unrelated pending language
work has been drained, and ends after this request's checkpoint. Stage clocks
run only for an already sampled request. If a response commits while a stage is
active, that stage is flushed before the sample closes; later RAII unwinding
cannot reopen the record.

Five alternating diagnostic-on/off pairs each used 10,000 responses at
concurrency four. Every run selected `linked-image` and validated all response
bodies and headers. Each diagnostic-on run recorded 156 sampled records, with
all three CPU stages present in all 156. Median stage CPU was 0.001 ms for
request materialization, 0.081 ms for dispatch, and 0.025 ms for checkpoint;
total owner CPU was 0.114 ms. The stage sum (0.107 ms) is below the total, as
required; clock failures, scope errors, and sample drops were all zero.

Paired diagnostic-on/off ratios were 1.038 for throughput (range
0.917-1.186), 1.009 for process CPU per response (0.823-1.030), and 0.931 for
p95 latency (0.835-1.222). The wide paired ranges cross 1.0, so this experiment
cannot establish either a stable measurement overhead or zero overhead. These
are diagnostic runs, not a performance comparison. The process-wide CPU results
are excluded from the performance score. The complete paired reports and
summary are retained at
`owner-cpu-substage-overhead-5x10000/summary.json` (unavailable retained target: `../research/evidence/vjblog-current-performance-2026-09-27/raw/ordinary-path-refresh/owner-cpu-substage-overhead-5x10000/summary.json`), with one ordinary-path report at
`owner-cpu-substages-warm-linked-image-2026-09-27.json` (unavailable retained target: `../research/evidence/vjblog-current-performance-2026-09-27/raw/ordinary-path-refresh/owner-cpu-substages-warm-linked-image-2026-09-27.json`).

Request-frame/value materialization is a small fraction of measured owner CPU
in this run. Dispatch remains the largest measured segment, but still combines
routing and handler/framework execution with JSON/response construction.
Existing samples do not separate those costs, so they do not justify optimizing
any one of them. Checkpoint wall time and owner CPU remain distinct; neither is
a proxy for worker CPU or time parked awaiting I/O.

## Mature-runtime mechanisms and VJ adaptation

[Node's event-loop and worker-pool guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop) separates short owner callbacks from expensive worker tasks; VJ needs the same phase separation before choosing where to move work. [V8's feedback-vector design](https://v8.dev/blog/improved-code-caching) keeps mutable execution observations separate from reusable code, a useful rule for keeping this diagnostic outside startup images and tier correctness. [Go's scheduler](https://go.dev/src/runtime/proc.go) uses distributed per-processor queues and explicitly avoids a global fast-path predicate; VJ can borrow the principle of local counters without adopting goroutine migration across its current VM owner boundary. [LuaJIT's trace recorder](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_record.c) demonstrates that dynamic-language optimization decisions require concrete execution observations, but its tracing architecture is not itself an answer to VJ's owner-loop and async costs.
