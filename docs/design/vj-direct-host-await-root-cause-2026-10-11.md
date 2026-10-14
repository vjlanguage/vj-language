# Direct Host Await Root Cause

## Status

Root-cause finding for the next runtime and standard-library design. No
performance claim follows from this document.

## Evidence

The ordinary VJ Blog source lane was run with 5,000 validated responses at
concurrency 16. The component profile recorded 1,673 `Await` boundaries and
6,676 database host calls. Boundary ownership attributed the awaits to
`healthResponse`.

The VJ implementation of `healthResponse` calls `std.db.query` twice. The
current `std.db` contract returns `Task<[[SqlValue]]>` for every query, and the
C++ database service always submits the operation to `NativeDatabaseOperations`
and resumes the VJ frame after worker completion.

The equivalent Node product prepares the health statements once and uses
`DatabaseSync` `.get()` on the default lane. Its `healthAsync` wrapper is
asynchronous at the HTTP boundary, but the database operation itself is
synchronous unless the explicit worker lane is selected.

Therefore the dominant sample compares a synchronous prepared database read
with a VJ worker Task, forcing VJ to pay Task creation, worker admission,
external wakeup, frame suspension, result publication, and resume costs for
short local SQLite reads. The C++ implementation language is not the root
cause; the host-effect contract is.

## Design decision

Split database effects into explicit synchronous and asynchronous APIs instead
of making every local database operation a `Task`:

- synchronous read APIs execute a bounded read on an admitted connection and
  return rows directly in the current checked frame;
- asynchronous APIs retain the current Task, worker, cancellation, and
  backpressure contract for operations that may block or contend;
- writes and transaction control remain asynchronous unless a separate
  ownership proof admits a synchronous form;
- a synchronous operation must fail or downgrade before execution when its
  connection, transaction, busy policy, or shutdown state cannot satisfy the
  synchronous contract.

The compiler and checked host contract must represent the distinction in the
function result shape and effect class. The scheduler must not infer it from a
benchmark environment variable or SQL text. The standard library should expose
both forms so application authors choose semantics deliberately.

## C++ product checkpoint

The C++ service now contains an explicit, opt-in host-owner policy for
read-only database calls. When selected by a future package or language-level
effect contract, a plain database query can be admitted on the execution owner
and completed through the existing `Task` publication path. SQLite determines
whether the statement is read-only; write statements fall back to the worker
queue. Temporary `SQLITE_BUSY` and `SQLITE_LOCKED` conditions also fall back to
that queue so its retry and backpressure semantics remain intact. Transaction
operations remain on the worker path.

The ordinary product currently selects `WorkerOnly`. This is deliberate: a
global opt-in would allow arbitrary large reads to block the execution owner.
The next design boundary is an explicit synchronous-read contract, including a
bounded-work and ownership proof, before product selection.

## 2026-10-11 steady-state attribution refinement

A long ordinary source-lane run changed the root-cause priority. Five
qualified diagnostic pairs at concurrency 16 and 5,000 `/health` requests
measured median VJ throughput at about `0.32x` Node, p95 latency at about
`1.92x`, and CPU per validated response at about `3.02x`. The earlier short
request batches therefore did not represent the sustained runtime cost.

The opt-in inline-read experiment is not a performance fix. It reduced the
profiled await count from about one boundary per request to three total for a
1,000-request run, but the 5,000-request cohort remained around `0.30x`
throughput and its p95 latency was about `3.56x` Node. It also moved database
work onto the execution owner. This rejects “worker await count alone” as the
complete explanation and the branch was returned to `WorkerOnly`.

The new opt-in function-turn accounting identifies `healthResponse` and the
middleware lambda as the largest VJ function CPU owners. The same run recorded
about 25 host calls and 257 boundary steps per `/health` request. The largest
host identities were String equality/concatenation/case conversion, route
policy rate limiting, database query, filesystem path checks, JSON stringify,
and UUID generation. SQLite phase time was only a small fraction of the
function and dispatch totals. The current root cause is therefore a broader
per-request execution-boundary cost: the checked frame repeatedly crosses
host, value-construction, and scheduler boundaries for work that Node keeps in
prepared closures and direct in-process operations.

These numbers are diagnostic and exclude profiling overhead. The next redesign
must measure and reduce the generic checked-frame and host boundary cost, not
special-case `/health` or merely remove an await. Candidate work is a prepared
operation plan and continuation that preserves ordinary host, cancellation,
and shutdown semantics while eliminating repeated per-request admission and
value-shape reconstruction. It must be validated on `/health`, `/api/posts`,
and `/api/metadata` before any broader claim. Function attribution is retained
in `vj-component-cost-health-functions-attributed-20261011.json`; it confirms
that the function-level timing gap is in `healthResponse` and the middleware
lambda, while phase totals remain overlapping diagnostic measurements.

The opt-in branch now has a maintained `test-component-database` gate. It
verifies that a read-only query can complete its Task on the owner and that a
write-shaped query falls back to the worker path. The ordinary product checks
continue to pass with the safe `WorkerOnly` selection.

A diagnostic source-lane acquisition of the opt-in branch is archived at
`docs/plan/evidence/direct-read-inline-20261011/`. It validated 300 responses
and recorded three await actions while exercising 406 database query calls.
The acquisition is explicitly excluded from Node.js parity and performance
acceptance.

## Required invariants

- synchronous reads cannot cross a worker or event-loop ownership boundary;
- connection and transaction leases remain owned by the same runtime domain;
- busy, cancellation, shutdown, and collection failures have explicit results;
- result rows are constructed and rooted before the host call returns;
- asynchronous calls preserve the current Task identity and cancellation
  behavior;
- the synchronous API is not used for writes, transactions, or unbounded work
  without a separate admission proof.

## Implementation order

1. Add a language-level host-effect class and separate checked signatures for
   synchronous database reads.
2. Implement the C++ connection-owner operation with bounded admission and
   direct result construction; keep the existing worker path unchanged.
3. Expose the API from `std.db` and migrate VJ Blog read handlers that match
   the synchronous contract.
4. Run the complete product correctness gates, including contention, failure,
   cancellation, shutdown, and database persistence.
5. Reacquire the same source and artifact workloads, then perform a new
   uninstrumented VJ/Node comparison. Do not count a smaller await count alone;
   CPU per valid response and latency must improve on the unchanged workload.

## Rejected shortcuts

Do not cache health results, special-case the health route, recognize SQL text,
or add a benchmark-only environment switch. Those approaches hide the host
effect contract and would not generalize to Express-shaped applications.

## 2026-10-11 rejected String-boundary experiment

A guarded experiment admitted allocating String host operations directly in the
checked frame after validating the operation plan and conservative heap
capacity. The host counters confirmed that String concatenation, case
conversion, and split no longer crossed the host scheduler boundary. The
ordinary five-round, 5,000-request `/health` cohort nevertheless remained at
about `0.32x` Node throughput, `1.91x` Node p95 latency, and `3.01x` Node CPU
per validated response. The change therefore did not address the dominant
cost and was removed from the maintained product path. The raw comparison and
function profile remain at:

- `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-inline-string-health-c16-20261011.json`
- `docs/plan/evidence/semantic-pack-host-contract-20261011/vj-component-cost-inline-string-20261011.json`

This result narrows the design target: removing one host family is insufficient;
the next change must reduce the complete per-request checked-frame and
continuation protocol while preserving host, cancellation, collection, and
shutdown semantics.

## 2026-10-11 async-child coalescing attribution

A controlled source-lane diagnostic toggled the product scheduler's existing
async-child coalescing and ran three 3,000-request `/health` rounds at
concurrency 16 for each setting. Coalescing enabled produced throughput of
`5,717–5,743` requests/second and p95 latency of `2.84–3.09 ms`; coalescing
disabled produced `5,761–5,798` requests/second and `2.83–3.02 ms`. CPU per
validated response was `0.203 ms` versus `0.200 ms`. The difference is within
run variation and disabling coalescing did not improve the path.

This rejects repeated child-slot scheduling as the sole dominant cost. The
product setting is restored to coalescing enabled. Evidence is retained in
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-coalesce-on-health-20261011.json`
and
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-coalesce-off-health-20261011.json`.
The next investigation must isolate native-to-checked host handoff and value
construction cost rather than changing scheduler coalescing policy.

## 2026-10-11 rejected native host completion experiment

A diagnostic attempted to execute every admitted direct host call through the
native frame's typed value access, including allocating and task-producing
contracts. Correctness was preserved for the measured `/health` responses, but
three source-lane rounds at concurrency 16 produced throughput of `4,177`,
`5,588`, and `5,571` requests/second, p95 latency of `10.28`, `3.29`, and
`3.59 ms`, and CPU cost of `0.253`, `0.213`, and `0.210 ms` per validated
response. The maintained baseline is about `5,720–5,800` requests/second and
`0.20–0.207 ms` per response on the same workload. The experiment was removed.

This rules out treating all host calls as synchronous native work. Allocation,
task publication, and host ownership still need a continuation design that
preserves the scheduler's admission and collection boundaries. The next design
must separate genuinely non-suspending host stubs from task-producing host
operations and measure the cost of each boundary independently.
Evidence: `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-native-host-inline-health-c16-20261011.json`.

## 2026-10-11 source admission call-boundary reduction

The source product previously published only the baseline checked tables. That
left transparent forwarding wrappers and proven scalar leaf calls as runtime
`CALL_DIRECT` boundaries. The existing proof-based forwarding and scalar-leaf
rewrites were available only to the optimized publication tier, so ordinary
source execution did not use them.

The source product now publishes with that existing optimized admission pass.
No new runtime path, value model, host contract, or fallback was introduced;
the same checked program is re-admitted after each verified rewrite. A three
round, 3,000-request `/health` source cohort at concurrency 16 measured
throughput of `5,861`, `5,998`, and `6,185` requests/second, p95 latency of
`3.45`, `3.19`, and `2.78 ms`, CPU of `0.203`, `0.200`, and `0.193 ms` per
validated response, and readiness of `50.7–53.0 ms`. The prior comparable
source cohort was about `5,720–5,800` requests/second and `0.200–0.207 ms`
CPU per response. This is a diagnostic improvement, not a Node parity claim;
artifact-lane and broader-route verification remain required.

Evidence:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-optimized-publish-health-c16-20261011.json`.

## 2026-10-11 checked-artifact admission alignment

The same verified publication tier is now used when loading a checked program
artifact. This keeps source and artifact execution on one call-boundary
contract instead of optimizing only the source compiler path. A three round,
3,000-request artifact `/health` cohort at concurrency 16 measured throughput
of `6,099`, `6,044`, and `6,225` requests/second, p95 latency of `3.07`,
`3.02`, and `2.66 ms`, CPU of `0.193`, `0.197`, and `0.187 ms` per validated
response, and readiness of `23.9–28.2 ms`. The artifact path passed response,
header, and shutdown validation in every round. These are initial diagnostic
results; full representative-route and Node comparison cohorts remain open.
Evidence:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-program-optimized-publish-health-c16-20261011.json`.

A two-round mixed public-read cohort covering `/health`, `/api/posts`, and
`/api/metadata` also passed body/header validation and clean shutdown. Because
the runner reports this mixed workload as one aggregate result, its measured
throughput was `7,606` and `7,865` requests/second with p95 latency `3.25` and
`3.04 ms`, and CPU `0.170` and `0.160 ms` per validated response. These values
are workload aggregates, not per-route scores, and are retained as supporting
evidence rather than a Node comparison.
Evidence: `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-optimized-routes-c16-20261011.json`.

## 2026-10-11 rejected JSON native stub

A narrow experiment admitted JSON parse, stringify, and validation as native
allocating host stubs. It preserved response correctness, but the three source
`/health` rounds measured `6,083`, `5,821`, and `5,879` requests/second with
p95 `3.21`, `3.46`, and `3.43 ms`; this did not improve the preceding
optimized-admission cohort and had a slower first readiness result. The change
was removed. JSON allocation still needs the general continuation/safepoint
design rather than a host-specific bypass.
Evidence: `docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-json-inline-health-c16-20261011.json`.

## Native handoff profile after admission rewrites

A one-round 1,000-request source profile was captured after enabling optimized
admission for source and artifact publication. The API process recorded
`235,052` native runs and `235,052` native handoffs. Handoff opcode counts were:

| Opcode | Meaning | Handoffs |
| ---: | --- | ---: |
| 12 | direct call | 48,737 |
| 13 | host call | 101,582 |
| 19 | indirect call | 1,986 |
| 24 | array primitive | 14,895 |
| 18 | resume value | 3,972 |

The previous unoptimized-admission profile recorded `94,557` direct-call
handoffs for the same 1,000-request `/health` shape. The rewrite therefore
removed roughly half of the direct-call handoffs before execution. Host-call
handoffs remain the largest single category, so the next architectural target
is a GC-safe typed host continuation, not further direct-call special cases.
The profile is retained at
`docs/plan/evidence/semantic-pack-host-contract-20261011/vj-component-cost-native-final.json`.

## 2026-10-11 typed runtime-kernel admission

The handoff identity profile separates the remaining host-call cost into
language-runtime operations and true external effects. The largest identities
were variant copy (`module 12, ordinal 4`: 32,000 handoffs), string equality
(`module 2, ordinal 5`: 22,839), variant construction (`module 12, ordinal 1`:
19,916), and string concatenation (`module 2, ordinal 7`: 8,937). These are
checked, non-suspending operations; sending them through the scheduler was an
avoidable continuation boundary.

The native host callback now executes admitted non-allocating operation plans
through the existing typed job kernel. Language-runtime string operations are
recognized as compiler-owned plans, and variant/optional operations use the
same aggregate kernel. No host-specific response shortcut or benchmark-only
path was added. On the unchanged source `/health` workload at concurrency 16,
1,000 requests measured `6,161` requests/second, p95 `2.72 ms`, and CPU
`0.200 ms` per validated response; response bodies, headers, and shutdown all
passed. The handoff profile fell from `101,582` to `27,820` host handoffs, while
the completed native host operations increased to `121,568`.

The remaining dominant identities are allocating string operations and actual
external effects (database and filesystem). They require a general
GC-safe allocation/continuation boundary; they are not candidates for another
identity-specific bypass. Evidence:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-runtime-kernel-health-c16-20261011.json`.

## 2026-10-11 direct-call handoff attribution

The remaining native handoff cost is not explained by host effects alone. A
target-level profile shows repeated native exits at ordinary managed calls:
`pathMatches` 21,846; `jsonField` 20,909; `integer` 9,001; `countFrom`
8,937; and `stringField` 7,944 over the same 1,000 `/health` requests. These
calls are small application or routing functions, but the baseline native tier
cannot cross their managed activation boundary. It exits, the scheduler
installs or returns the child activation, and the next advance re-enters native
code.

This identifies the larger remaining root cause as a missing native managed-call
contract, alongside the already measured allocating host boundary. A temporary
policy that permanently deoptimized an activation after its first unsupported
call reduced native runs from `235,052` to `94,887`, but throughput fell from
`6,161` to `5,801` requests/second. The policy was removed. The replacement
needs a typed same-runtime call mechanism or broader checked inlining with
preserved GC and async boundaries.

Evidence:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-source-runtime-kernel-targets-health-c16-20261011.json`.

The first direct managed-call ABI prototype was removed after the product
repetition test produced an intermittent HTTP 500. The failure is retained as
evidence rather than treated as a performance result:
`docs/plan/evidence/semantic-pack-host-contract-20261011/vjblog-native-managed-call-failure-20261011.log`.

## 2026-10-12 explicit synchronous read effect

The remaining database boundary has been split by effect semantics. The new
`queryDatabaseSync` intrinsic returns `[[SqlValue]]` directly and is admitted
only for the live execution owner, a read-only SQL statement, and a bounded
result publication. It acquires an accepted SQLite read lease, executes the
query, and publishes rows into the existing rooted value construction. It does
not create a `Task`, pending record, wakeup, worker submission, or suspended
frame. `queryDatabase` and all write and transaction operations retain their
asynchronous contracts.

VJ Blog `/health` now uses this explicit synchronous contract for its two
read-only probes. The ordinary public artifact was rebuilt and the real HTTP
correctness gate passed, including readiness recovery, response validation,
headers, errors, and CORS. This is a root-boundary change, not a global inline
query policy: SQL classified as requiring a writer is rejected by the sync
contract and must use the asynchronous API.

## 2026-10-12 same-owner synchronous managed effects

A synchronous managed call can contain an allocating host operation that is
still safe to complete on the current owner. Previously the native direct-call
path treated every such operation as a scheduler boundary. The frame kernel
now has a non-destructive inline-effect probe: `Unsupported` leaves the child
runnable for the ordinary scheduler, `Failed` poisons the child, and
`Completed` advances the admitted cursor in place. The native managed-call
path uses it for host operations already proven by `ComponentInlineHost`.

This keeps asynchronous calls and unsupported effects on their required
boundaries while removing the artificial boundary for synchronous operations
such as string trimming and UUID construction. The probe does not bypass root
ownership or signature validation; it reuses the existing checked frame and
host contracts.

The follow-up diagnostic profile over 100 real `/health` requests recorded
5,413 native direct calls and 274 fallbacks. Every fallback had rejection
reason 3 and targeted an asynchronous function; no synchronous managed-call
fallback remained in that sample. The profile is diagnostic only and is not a
throughput or latency result. Asynchronous targets remain boundaries by design
because they may suspend on external effects.

## 2026-10-12 async continuation fusion rejection

A prototype attempted to keep a direct asynchronous callee in the caller's
job when its result was immediately awaited. The real migration path rejected
it with `call result shape differs`. The failure exposes a real contract
boundary: an asynchronous call produces a `Task`-shaped value owned by the
producer, while the callee frame returns its underlying value. Reusing the
synchronous `finish_call` transfer therefore confuses task construction with
await completion. The prototype was removed and the product path was rebuilt;
no asynchronous fusion claim is made. Any future replacement must define an
explicit producer/continuation representation before changing frame ownership.

## 2026-10-12 fused async continuation design boundary

The existing asynchronous call contract has two distinct shapes and they must
remain distinct:

- `result_shape` is the published `Task<T>` value placed in the caller's
  receiver before the child starts.
- `completion_shape` is the `T` value produced when the child returns and the
  producer fulfills that Task.

The rejected prototype collapsed these shapes by entering the child through
`finish_call`. That is invalid because `finish_call` transfers a synchronous
return value, while an asynchronous call publishes a Task and settles it
later.

The replacement design is an owner-local fused continuation, not a synchronous
call. Its admission contract is:

1. Reserve and publish the child Task in the caller's receiver.
2. Advance the caller past the call before executing the child.
3. Keep the child frame and its producer record in the same
   `ComponentJobFrames` owner; no scheduler slot or second job object is
   created.
4. Allow the child to suspend on the normal Task/host notification protocol.
5. On child return, validate and fulfill its producer using `completion_shape`,
   retire only the child frame, and resume the already-advanced caller.
6. On failure or cancellation, reject or cancel the producer exactly once,
   retire the child, and propagate the failure through the owning root.

The fused record therefore needs an explicit parent handle and producer
publication state. It must never call synchronous `finish_call`, must never
copy the child result into the caller's Task-shaped receiver, and must preserve
root ownership, task-store identity, and collector enumeration. Fusion is
admitted only for a checked direct async call whose Task value has no observable
use other than the immediately following Await; all other async calls retain
the existing producer/job boundary until this contract is implemented and
verified.

## 2026-10-12 owner-local fusion implementation

The owner-local continuation was implemented for checked direct async calls that
carry the continuation-fusion admission bit. The implementation publishes the
Task, advances the caller, creates the child frame in the existing job owner,
and attaches a producer to that child frame. Child return settles the producer
with `completion_shape` and retires only the child frame. The old root-only
producer settlement assumption was removed in favor of a deepest-frame
invariant.

ReleaseFast, migration, the representative VJ Blog HTTP gate, and the async
route success/rejection/abort gate all passed after the change. These are
correctness results; no throughput or latency claim is made until a fresh
ordinary-path diagnostic and equivalent Node comparison are acquired.

## 2026-10-12 indirect async continuation coverage

The same owner-local producer path now accepts an authenticated indirect async
invocation when its Task result is consumed directly by the caller's following
Await. Closure capture installation remains explicit and uses the selected
function identity; native indirect callables remain host effects. Indirect
calls without this exact continuation shape retain the ordinary scheduler
producer path.

ReleaseFast and the rebuilt VJ Blog public API and async route gates passed
after this extension. This is still correctness evidence, not a performance
comparison.

## 2026-10-12 async boundary diagnostic accounting

The component diagnostic profile now records owner-local fused entries and
completions separately from independent scheduler child creation. Six ordinary
VJ Blog route-boundary samples produced 252 fused entries, 252 fused
completions, and 60 scheduler children. The raw append-only profile and exact
commands are archived under
`docs/plan/evidence/2026-10-12-async-owner-fusion/`. The counts are diagnostic
boundary evidence only; they are not throughput, latency, startup, or Node.js
results.

The target-attributed diagnostic sample identified the remaining independent
children as `httpPolicies::applyApiPolicies` (58),
`publicHealthRoutes::healthResponse` (59),
`publicPostListRoutes::handlePosts` (67), and `httpRouter::dispatch` (377).
This narrows the next investigation to the indirect handler continuation
shape; it does not justify treating those calls as fusible until their Task
receiver and suspend terminator are proven equivalent.

## 2026-10-12 tail async return fusion

The target attribution showed that the remaining scheduler children were
middleware and route-handler wrappers returning an async child Task directly.
They were not immediate-await cases: their checked terminator was `RETURN`, so
the original fusion rule (which accepted only `SUSPEND`) correctly excluded
them, but left an avoidable scheduler boundary.

The admission rule now accepts a checked call whose Task receiver is consumed
by either the following `SUSPEND` or the following `RETURN` terminator. The
same producer remains owner-local; the parent advances first, and child
completion settles the producer before the parent returns its already-published
Task. The 2026-10-12 diagnostic sample recorded 52 fused entries/completions
and zero independent scheduler children, including targets 58, 59, 67, and
377. The raw profile is archived under
`docs/plan/evidence/2026-10-12-async-owner-fusion/`.

## 2026-10-12 concurrent database admission finding

The retained HTTP workload exposed a separate product-level root cause. The `/health` route used two `db.querySync` calls per request while the runtime opened a fixed two-connection SQLite pool. Under concurrency four, synchronous admission returned `SQLite pool has no available connection`; the HTTP coordinator converted that execution failure into a generic 500 response. Mature server runtimes queue database work behind the pool instead of rejecting an otherwise valid request. The route now uses the existing asynchronous `await db.query` path, so database admission is queued and completion remains scheduler-owned.

A focused concurrency-four run with 20 validated requests passed after this change. A longer run then exposed a SIGSEGV in `ComponentValueAccess::publish_reference`: the execution frame vector reallocated during a nested native direct call while a borrow retained a reference to a frame-owned layout. The frame stack now uses `std::deque<Record>` for stable record addresses, and `ComponentValueAccess` owns snapshots of the admitted layout/reference domains instead of referencing mutable frame members. A retained concurrency-four run with 100 requests completed with 100 validated HTTP responses and no crash.


The post-fix Node comparison is retained at `docs/plan/evidence/2026-10-12-tail-fusion-baseline/vjblog-node-comparison-deque-domain.json`. It contains three validated pairs at concurrency 1 and three at concurrency 4. The sample gate remains incomplete because it requires ten qualified pairs; the data is diagnostic only. At concurrency 4, median VJ throughput was 10,961.8 requests/second versus Node 8,191.5 (1.304x VJ/Node), while median startup was 103.7 ms versus 67.2 ms (1.544x). At concurrency 1, median throughput was 3,852.0 versus 4,630.1 (0.889x), and median startup was 106.5 ms versus 66.9 ms (1.605x). These figures do not close the product goal.

## 2026-10-12 checked-package boundary verification

The source owner no longer has to rebuild the execution graph on every ordinary
launch when an authenticated adjacent package exists. `vj build --emit program`
publishes a `.vjp` image and a source manifest containing the complete reachable
source set. `vj run app.vj` validates that manifest and directly restores the
checked image; a source change invalidates the image and returns to the compiler
path. The invalidation check passed for two dependency mutations, while a
direct `vj run entry.vjp` continued to execute the immutable original image.

A fresh equivalent VJ Blog comparison of the explicit checked-program product
path passed three pairs at each concurrency. Median startup was 26.9 ms versus
58.8 ms for Node at concurrency 1 (0.457x), and 26.7 ms versus 58.7 ms at
concurrency 4 (0.456x). Median throughput was 4,547.5 versus 4,992.3
requests/second at concurrency 1 (0.876x), and 10,903.2 versus 9,509.8 at
concurrency 4 (1.160x). These are diagnostic samples below the ten-pair gate;
they establish the package path's cost profile, not final goal completion.

The remaining source-cold gap is therefore a separate product mode: it is the
intentional first launch after a missing or invalid package. It must not be
used as evidence that a valid packaged `vj run app.vj` launch reconstructs the
execution graph. Future work must either publish the package before deployment
or measure this source-cold path separately from ordinary packaged startup.

## 2026-10-12 ordinary packaged launch gate

The ordinary source invocation was rerun without `VJ_RUN_USE_ADJACENT_ARTIFACT=0`:
`vj run vjblog/api.vj`. Every qualified VJ round reported `Checked package`, so
this is the product's source command with package discovery, not an explicit
`vj run app.vjp` substitute. Ten interleaved pairs at each concurrency passed
response, header, lifecycle, and execution-path validation.

At concurrency 1, median startup was 27.3 ms versus Node 64.7 ms (0.438x),
throughput was 4,580.4 versus 5,328.9 requests/second (0.887x), p95 latency
was 0.349 versus 0.295 ms (1.117x), and RSS was 48.4 versus 77.0 MB (0.629x).
At concurrency 4, median startup was 26.8 versus 59.9 ms (0.444x), throughput
was 11,078.9 versus 9,555.8 requests/second (1.160x), p95 latency was 0.694
versus 0.868 ms (0.804x), and RSS was 48.1 versus 77.0 MB (0.626x). The full
report is retained under
`docs/plan/evidence/2026-10-12-ordinary-packaged-run/`.

The initial two-times median threshold is met on this workload. One
concurrency-one VJ round was a 52.2 ms startup outlier, so stability across
broader workloads remains open; this is not a claim that the full language goal
has been completed.

## 2026-10-12 source-cold single-owner handoff

Source-cold tracing identified a second root cause after the package-boundary
fix. The old fallback compiled a checked source program, froze it for artifact
publication, serialized it, read the newly written file, restored a second
component, and only then started the server. The same process therefore paid a
second table/layout/call-site admission cost on its first launch.

The source path now freezes and emits the native image once, runs that in-memory
component immediately, and publishes the serialized package in parallel for
subsequent launches. ReleaseFast, checked-package invalidation, the real HTTP
integration, and async route gates pass after the change.

Ten validated source-cold pairs at each concurrency now show startup ratios of
0.949x Node at concurrency 1 and 0.963x at concurrency 4. Throughput ratios are
0.856x and 1.190x; p95 ratios are 1.215x and 0.803x; RSS ratios are 1.209x and
1.209x. CPU-per-response is still coarse and marked unstable by the harness.
The full evidence is under
`docs/plan/evidence/2026-10-12-source-cold-current/after-async-publication/`.

## 2026-10-12 product adoption of bounded inline database reads

The database service already had a checked `InlineReadQueries` policy, but the
product host binding forced `WorkerOnly`, leaving every local read to create a
worker operation, publish a Task, wake the owner, and resume through an Await
boundary. That was the dominant remaining cost in VJ Blog: an artifact profile
recorded 2,368 dispatch calls and 367,355 Await steps for 1,000 requests.

The product binding now selects `InlineReadQueries`. The service still admits
only read-only SQL on an accepted live connection. Writer SQL and temporary
SQLite contention fall back to the worker queue, and all public Task,
capability, cancellation, and publication contracts remain unchanged.

The ordinary VJ Blog HTTP cohorts then passed response and shutdown validation:

| Lane | Requests/pair | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Source cold | 10,000 | 0.952x | 0.671x | 1.401x | 1.307x | 0.950x |
| Source cold | 100,000 | 0.899x | 0.611x | 1.708x | 1.573x | 0.749x |
| Checked artifact | 10,000 | 0.389x | 0.664x | 1.578x | 1.304x | 0.514x |
| Checked artifact | 100,000 | 0.396x | 0.610x | 1.702x | 1.577x | 0.406x |

All metrics are median paired VJ/Node ratios from ten qualified pairs. The
artifact long p95 moved from 2.161x to 1.702x, and the source long p95 moved
from 2.306x to 1.708x. The measured change therefore addresses a common
cross-layer cause rather than a benchmark-only path.

## 2026-10-12 shared native admission facts across reusable jobs

The remaining native admission profile showed that direct-call eligibility was
cached inside each request job. That cache scope repeated the same transitive
proof when the bounded scheduler admitted a fresh activation. The scheduler now
owns one eligibility cache for the authenticated program and its bound product
owners and passes it to reusable jobs. Because `ComponentJobScheduler` is
owner-thread confined, cache writes are serialized with admission and do not
need a second synchronization path.

The change is deliberately limited to admission metadata. It does not bypass
checked program validation, alter native call semantics, change Task ownership,
or introduce a benchmark-only selector. The diagnostic profile fell to 19
eligibility rejections during a 10,000-request artifact load. The corresponding
scored cohort improved throughput from 0.664x to 0.696x, p95 from 1.578x to
1.471x, and CPU/response from 1.304x to 1.237x versus Node. These measurements
confirm repeated admission proof as a real cost; long-load validation remains
open.

## 2026-10-12 direct asynchronous fallback root cause

A diagnostic run isolated the remaining `nativeDirectRejects=3` count. The
failure was not a missing Task owner or an invalid asynchronous signature. The
fused path attempted to push the asynchronous continuation into the requesting
job's bounded `ComponentJobStorage` and returned:

`typed job frame storage capacity exhausted`

The request job currently uses one bounded arena for both synchronous activation
frames and every still-pending fused asynchronous child. Under sustained
concurrency, pending children consume that arena; later direct asynchronous
calls fall back to scheduler-owned child jobs. That fallback is semantically
correct but reintroduces job admission and wakeup work, which explains the
remaining CPU and throughput gap after database reads and repeated eligibility
proofs were removed.

The required redesign is to give suspended asynchronous continuations a
separate heap-owned continuation arena or equivalent detached frame owner. The
synchronous activation arena must remain bounded independently. The new owner
must participate in root enumeration, Task publication, cancellation, and
shutdown before the fused path can be widened. Increasing the existing limit
alone is not an acceptable fix because it only moves the same shared-capacity
failure point.

## 2026-10-12 detached continuation arena prototype

The first structural implementation of the continuation redesign adds a second
bounded `ComponentJobStorage` owner to each typed job. Fused asynchronous child
frames use that arena; synchronous activation frames remain in the original
arena. `Handle` now carries its storage owner, and transfer, publication,
collection, cancellation, and root enumeration select the correct arena. This
preserves checked ownership and lets pending continuations outlive the
synchronous activation budget without silently enlarging that budget.

A diagnostic 1,000-request artifact run reduced direct asynchronous fallback
from 1,531 to 182. The implementation compiled and the HTTP benchmark validated
all response and shutdown contracts. The performance result is mixed: the
10,000-request cohort measured throughput 0.666x, p95 1.573x, and CPU 1.289x,
while the preceding shared-admission-cache cohort measured 0.696x, 1.471x, and
1.237x. The 100,000-request cohort measured 0.620x, 1.668x, and 1.551x.

This confirms the ownership boundary is correct enough to remove the original
capacity cause, but the extra arena and cross-arena transfer checks currently
cost more than they save. The prototype remains an intermediate design, not a
final performance claim. The next iteration must use a lower-overhead
heap-owned continuation record or a per-task segmented continuation allocator,
with root and cancellation integration retained.

## 2026-10-12 same-arena-first continuation refinement

The detached-arena prototype was refined to attempt the original synchronous
arena first. Only a real capacity failure detaches the child into the
continuation arena. This keeps the common fused path on one storage owner while
preserving a separate bounded owner for bursts of suspended Tasks.

The refined 10,000-request cohort measured throughput 0.687x, p95 1.394x, and
CPU 1.255x. The 100,000-request cohort measured throughput 0.622x, p95 1.658x,
and CPU 1.547x. This is materially better than the full-detachment prototype,
but long-load CPU remains slightly worse than the preceding shared-admission
cache result. The hybrid boundary is retained as the current implementation
because it fixes the confirmed capacity failure without imposing cross-arena
transfers on every async call.
