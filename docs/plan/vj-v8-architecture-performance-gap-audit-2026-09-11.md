# VJ and Node.js/V8 Architecture and Performance Gap Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-11
**Reference runtime:** Node.js v26.8.2 with V8 14.6.202.34
**Status:** Active engineering baseline; this document does not mark any VJ
runtime milestone complete.

## Primary upstream source map

The pinned comparison target is Node.js `26.8.2` with the vendored V8
revision `14.6.202.34-node.26`. Node keeps V8 under `deps/v8/`; the upstream
V8 `main` tree is used for design review, while the pinned Node revision is
used for behavior and version-sensitive comparisons.

| V8 source area | Design to study | VJ owner boundary |
| --- | --- | --- |
| [`src/snapshot/code-serializer.cc`](https://github.com/v8/v8/blob/main/src/snapshot/code-serializer.cc) and [`src/snapshot/startup-serializer.cc`](https://github.com/v8/v8/blob/main/src/snapshot/startup-serializer.cc) | Separate startup state serialization from later code serialization; validate external references and reject stale artifacts. | `src/vm/`, startup-image serializer/deserializer, artifact identity and lazy body provider. |
| [`src/interpreter/`](https://github.com/v8/v8/tree/main/src/interpreter) | Keep a compact baseline execution format with explicit bytecode offsets and frame state. | `src/vm/` bytecode dispatch, baseline frame entry, and async resume metadata. |
| [`src/compiler/feedback-source.h`](https://github.com/v8/v8/blob/main/src/compiler/feedback-source.h), [`src/compiler/bytecode-graph-builder.cc`](https://github.com/v8/v8/blob/main/src/compiler/bytecode-graph-builder.cc), and [`src/compiler/turboshaft/`](https://github.com/v8/v8/tree/main/src/compiler/turboshaft) | Distinguish static contracts from runtime feedback, build optimized graphs from observed behavior, and publish code only after validity checks. | `src/codegen/`, `src/vm/` feedback records, tier queue, generation checks, and publication guards. |
| [`src/deoptimizer/`](https://github.com/v8/v8/tree/main/src/deoptimizer) | Treat assumptions as recoverable dependencies and materialize an exact lower-tier frame on failure. | `src/vm/` frame-state recovery, continuation recovery, and deoptimization metadata. |
| [`src/sandbox/`](https://github.com/v8/v8/tree/main/src/sandbox) and [pointer compression](https://v8.dev/blog/pointer-compression) | Keep representation and isolation contracts explicit at runtime boundaries. | VJ tagged-value ABI, managed/native slot ownership, C ABI boundaries, and GC handles. |
| [Torque](https://v8.dev/docs/torque) builtins and V8 runtime helpers | Make builtin contracts explicit and generated/checked at the implementation boundary. | `src/runtime/`, `src/stdlib/`, semantic builtin declarations, and native entry registration. |

The adoption rule is architectural, not textual: VJ must reproduce the
properties that make these mechanisms reliable—source-free restore, compact
baseline entry, feedback-directed specialization, exact recovery, and
boundary-checked representations—using VJ bytecode, VJ ownership, and the
stable C ABI. V8's JavaScript object layout, garbage-collector assumptions,
and internal pointer model are not implementation dependencies for VJ.

**2026-09-21 continuation contract correction:** the earlier bounded baseline
continuation entry was proven unsafe when the restored suffix contained a
second asynchronous call. The source-backed nested-await fixture reproduced a
second resume at the original offset after its parked frames had already been
cleared. The runtime now records whether the restored suffix contains another
call/suspend boundary and keeps that suffix on the interpreter-owned segmented
path; only a single non-suspending suffix may use the current baseline or
mid-tier entry. ReleaseFast source-lane verification passed
`testVmAwaitNestedAsync`, `testVmAwaitNestedAsyncPending`,
`testNativeStacklessMultiAwait`, `testAsyncAwaitServerPipeline`, and
`testVmAwaitContinuationCache`. This restores correctness and preserves the
single-segment optimization, but it explicitly leaves the general multi-state
optimized continuation map open. The next owner is a compiler-generated frame
map plus precise GC-root map for every suspension state; Node/database parity
must remain gated until that owner is complete.

**2026-09-17 fresh ReleaseFast performance baseline:** the rebuilt native
VJBlog artifact completed three populated `/api/posts` rounds at concurrency
`1/4/16/64`, with `80/80` validated response bodies and `200:80` status counts
in every row. Mean throughput was `3806/5031/4581/3957` requests/s for VJ and
`4877/8764/7991/6890` for the Node-equivalent lane. Mean p95 was
`0.397/1.693/4.620/17.541` ms for VJ and `0.364/1.039/8.088/10.494` ms for
Node. VJ RSS was approximately `17-19 MiB`, versus `64-65 MiB` for Node. This
confirms a real memory advantage but a remaining throughput and tail-latency
gap; it is not Node parity or GA evidence. Full methodology is recorded in
`docs/plan/evidence/vjblog-releasefast-node-populated-matrix-2026-09-17.md`.

**2026-09-17 production route revalidation:** a rebuilt native VJBlog
`GET /api/posts?page=1&pageSize=3` run recorded the route activation and both
database async children as `stackless=1`. The populated response was HTTP 200;
the trace showed one completion and one cleanup for each task, with no fiber
mode, duplicate settlement, or duplicate cleanup. The detailed trace and
focused checks are recorded in
`docs/plan/evidence/vjblog-stackless-database-route-2026-09-17.md`. This
corrects the stale multi-state status note below; it does not close the full
route matrix, cancellation coverage, startup-state handoff, Linux acceptance,
or GA.

**2026-09-17 stackless await microtask ordering:** the native stackless path
now routes settled plain values, settled Promises, and completed native futures
through the microtask hop before resuming. The focused S2 suite passes with
VM/native ordering parity, including Promise reactions, timers, rejection, and
async-main lifetime checks. The complete VM suite still has unrelated
intermittent optimizing-recovery failures and is not represented as GA
evidence.

**2026-09-17 branch-aware continuation validation:** the native continuation
plan now permits a prior await-owning block to be the direct predecessor of a
conditional second-await state. This removes a false CFG rejection without
weakening reciprocal-edge or future-state checks. Both native branch fixtures
enter the stackless path and preserve their expected results; a rebuilt
VJBlog `/api/posts` request likewise shows one stackless task through the
database await chain. This is the V8-style distinction between an explicit
resume-state graph and ordinary CFG reachability; populated-load and full
Node-parity evidence remain open.

**2026-09-17 single-await database leaf admission:** the native continuation
classifier no longer conflates a multi-block function with a multi-state
function. A database async wrapper with one await, an entry-block suspension
point, valid CFG metadata, and no live spill slots now uses the existing
stackless state path. Admission remains conservative for predecessor-sensitive
single-await bodies and recursive pre-await calls because their frame
reconstruction is not yet implemented. An isolated SQLite VJBlog run served
page 1 and page 99 repeatedly with HTTP 200 responses and one stackless task
per request. This applies the V8 principle of explicit resume-state
eligibility and fail-closed frame reconstruction; it does not claim
completion of the multi-await handler or GA.

**2026-09-17 multi-state async continuation gap confirmed:** the production
VJBlog `/api/posts` route now enters a stackless route activation and performs
tail transfer into its nested async handler, but the handler still uses the
conservative fiber path. The handler has multiple `await` sites separated by
conditional control flow, including the out-of-range page count and replacement
query branches. The current native admission/lowering contract supports only a
bounded continuation shape, so this is a compiler capability gap rather than a
database requirement. The next implementation owner is a general VJ async
state machine: one explicit resume state per await, continuation-owned live
slots, branch-correct resume edges, and exact rejection/deoptimization recovery.
No stackless credit is claimed until the multi-await handler passes VM/native
parity and a real database-backed request matrix. This follows the same
separation used by V8 between resumable interpreter state and optimized code
publication; it does not copy V8 object internals.

**2026-09-16 tier-up publication quality guard:** owner-thread publication now
rejects a feedback-directed replacement when it removes an existing typed
field specialization, introduces a dynamic boundary into a body that had none,
or increases boxed values in the installed representation region. The lower
tier remains executable, the attempted budget is retained so future higher
feedback tiers remain eligible, and the rejection reason is recorded in the
tier trace. The VJBlog continuous mid-tier gate now passes with the stable
handler graph at 288 nodes, 43 blocks, four field operations, four typed field
loads, and three aggregate operations. This closes a code publication
regression; it does not claim that the higher-budget compiler graph itself has
recovered the lost alias specialization, nor does it close the full Node matrix
or GA readiness. Evidence:
`docs/plan/evidence/vj-v8-tier-up-publication-quality-2026-09-16.md`.

**2026-09-16 asynchronous continuation compilation:** continuation promotion
now uses the bounded mid-tier worker pool. The owner snapshots feedback and
resume metadata, and the owner thread publishes only generation- and
module-matching code into the function-owned continuation cache. The prepared
VJBlog `/api/posts` ReleaseFast lane returned `2000/2000` successful responses
over two 1000-request rounds at concurrency 1, with throughput of `4848` and
`5260` requests/s and p95 latency of `0.402` and `0.333` ms. This removes
continuation compilation from the request critical section; cross-process code
persistence, the complete Node matrix, Linux acceptance, and GA remain open.
Evidence: `docs/plan/evidence/vj-v8-static-call-continuation-2026-09-16.md`.

**2026-09-16 synchronous-call continuation admission:** continuation call
classification now uses the reconstructed callee stack and existing static
global target metadata. Synchronous native and managed calls can remain in the
optimized suffix, while unknown and suspend-capable calls remain rejected.
`zig build test-vm` passed `417/417`. A ReleaseFast prepared VJBlog
`/api/posts` run at concurrency 1 returned `2000/2000` HTTP 200 responses over
two 1000-request rounds, compiled three continuation entries, and recorded
zero continuation admission rejections. This closes a false boundary
rejection, not cross-process optimized-code persistence, complete route-region
fusion, the full Node matrix, or GA readiness. Evidence:
`docs/plan/evidence/vj-v8-static-call-continuation-2026-09-16.md`.

**2026-09-16 metadata-only typed-leaf admission:** VJ now permits a bounded
same-module Mid-tier leaf to be built from a complete integer call contract
when no invocation profile exists. Multi-block, dynamic, cross-module, and
incomplete-signature calls remain feedback-gated. The compiler, bytecode
(`61/61`), and VM (`417/417`) checks passed. A fresh linked `/api/posts` run
served `120/120` HTTP 200 responses; its handler graph measured `270` live
nodes and `34` blocks, while integer boxing remained at `3`. This is a
verified graph-shape improvement, not representation closure or GA readiness.

**2026-09-16 qualified async-result propagation:** VJ now resolves the
source-level result type of an imported async wrapper through its module-owned
declaration metadata before using the Promise/task transport signature. This
removes three explicit `any` bindings and integer casts from the VJBlog
`/api/posts` handler and changes the repository contract to return `int`
directly. A no-cache bytecode build succeeded, and a fresh linked run served
`120/120` HTTP 200 responses with clean shutdown. The selected async-body
graph measured `270` nodes, one dynamic boundary, and three integer boxing
nodes with zero handler-level tier deoptimizations. This is a direct fix for
qualified async signature loss, not proof of complete V8-level representation
closure or GA readiness.

**2026-09-16 lazy metadata and continuation materialization boundary:** VJ
now records a lazy function's declared return type in its function-table
placeholder before the body is materialized. Mid-tier typed-call admission can
therefore make a representation decision from signature metadata, then insert
the required use-point INT64 check with the call's existing lazy recovery
state. At the async park boundary, scalar-bitmap slots are converted to valid
tagged values in the parked continuation copy before representation-mask
discovery; continuation analysis no longer dereferences raw integer bits as
heap objects. This follows V8's separation of function metadata, optimized
representation state, and deoptimization/continuation frame materialization.
The bytecode suite passed `61/61`, the VM suite passed `417/417`, and a fresh
linked VJBlog `/api/posts` run completed `120/120` HTTP 200 responses with
clean shutdown. The run measured `621.612 ms` time to ready, `399.927`
requests/s, and `11.614 ms` p99 latency; the selected handler graph still
contains three integer boxing nodes. This is a correctness and boundary
milestone, not a claim of V8-level parity or GA readiness.

**2026-09-16 representation admission repair:** following V8's separation of
value representation selection from machine-code lowering, VJ corrected the
ordinary CFG merge owner that had rejected tagged integer constants even when
they were statically constant integers. The focused regression and full VM
suite passed `417/417`; a fresh linked VJBlog `/api/posts` run served `120/120`
successful responses while reducing the selected async-body graph from `302`
to `294` nodes and integer boxing from `4` to `3`. The result is direct
root-cause evidence that the first async-body widening site is fixed. The
remaining three boxes include managed ABI materialization and a typed managed
call-result boundary, so this does not yet establish V8-level representation
closure or GA performance.

**2026-09-16 async-body representation boundary audit:** a linked VJBlog
`/api/posts` run completed `120/120` HTTP 200 requests. The selected
`handlePostsListAsync$asyncBody` graph contained `4` integer boxing nodes; each
was traced from `HTTP_REQUEST_QUERY_POSITIVE_INT` to an ordinary CFG phi or
comparison consumer. The continuation cache and continuation entry
representation contract were not the owner of these nodes. This separates
continuation-entry optimization from async-body SSA representation selection,
following the same principle used by V8's representation-aware SSA and machine
instruction selection. The async-body frame/CFG representation contract and a
repeatable box-count reduction are still open.

**2026-09-16 synchronous-call admission and continuation guard evidence:**
the continuation decoder no longer rejects every call opcode. It now rejects
only calls whose bytecode contract or observed target carries `ASYNC` or
`ASYNC_CALL` semantics; known synchronous managed calls and native helpers may
remain in the optimized suffix. This follows V8's separation between an
ordinary optimized call and a suspension/deoptimization boundary. The source
fixture `tests/misc/testVmAwaitContinuationSyncCall.vj` passes and its trace
records one continuation compilation followed by optimized continuation
execution. The VM fixture
`mid_tier_async_continuation_deopts_on_object_shape_miss` also proves the
continuation code emits an object-shape guard, returns the expected value for
the trained shape, and publishes an exact `BC_O_GET` recovery state for a
different shape. This closes the direct guard-state evidence gap only; an
end-to-end parked async activation that observes the guard miss through the
task coordinator and then completes its Promise is still required.

**2026-09-16 async continuation baseline-entry slice:** VJ now resumes a
parked async activation at its recorded owner frame instead of re-entering a
generic `promise.awaitValue` helper frame. The owner frame index, exact bytecode
offset, parked slot window, and helper-frame trimming are validated before
restore. A nested baseline continuation is allowed to use an already-active
baseline frame as its parent, matching the nested Promise-job execution
boundary used by the host event-loop checkpoint. The resolved value is placed
according to the exact baseline entry stack height: it overwrites an existing
operand slot when the continuation PC already accounts for the result, and is
appended only when the entry expects one additional operand.

The focused VM fixtures `testVmAwaitNestedAsync.vj` and
`testPromiseReactionMicrotask.vj` pass after the change. A continuation trace
for the nested async fixture records `baseline_entry_attempted=true` for both
owner resumes and the helper resume, with `baseline_entry_executed=true` for
the second owner resume and the helper resume; no continuation preflight
rejection is recorded. This is a real baseline continuation result plus a
first bounded optimizing suffix result: a suffix that contains no later
call/suspend boundary now gets an independent Mid-tier code object and
executes from restored frame slots. Suffixes that contain another
call/suspend boundary are rejected explicitly; they do not enter machine code
until the suspend-safe split protocol exists. The general deoptimization-safe
Mid-tier resume contract and full Node comparison remain open.

**2026-09-16 suspend-point code-table slice:** the task-owned optimizing
continuation state is now a table keyed by the exact resume bytecode offset.
Parking at a new suspend point compiles and retains a new suffix entry; a
later visit to an already compiled offset reuses that entry. All entries are
destroyed together when the task settles, is cancelled, or becomes invalid.
The nested async fixture still passes and its trace shows one rejected
suffix, one compiled 512-byte suffix, and one executed Mid-tier continuation.
This is a bounded lifetime and lookup improvement, not yet a function-owned
code cache, concurrent compiler queue, deoptimization metadata table, or
general multi-await optimizing protocol.

The new `testVmAwaitContinuationCache.vj` fixture starts two activations of
the same async function. Both activations reach the same resume offset; the
trace records one `continuation_mid_tier_compiled` event and two
`continuation_mid_tier_executed` events, with the second activation observing
`optimized_resume_entry_ready=true` without another compilation. This is the
first direct evidence that the continuation code is shared across task
instances rather than merely retained inside one task.

The cache key now also records the runtime module identity and continuation
stack depth. Resume lookup rejects an entry when either value does not match
the current function activation, so a module reload or frame-shape change
cannot silently execute stale machine code. This is the initial code validity
contract; dependency invalidation, guard materialization, and deoptimization
metadata remain separate work.

**2026-09-16 async continuation deoptimization boundary:** a Mid-tier
continuation that publishes frame-state metadata now enters the existing VM
frame materializer, validates the owner return slot, reconstructs the
interpreter-compatible frame chain, and continues execution at the recovered
bytecode state. The task resume coordinator records that the frame was already
completed, so it does not finish the same frame twice. The normal nested async
and shared-cache fixtures pass after this integration. A dedicated
guard-failure fixture now forces the continuation machine-code guard to publish
this exact recovery state. End-to-end execution through a parked async task,
including Promise settlement after the recovered continuation, is still
required before this boundary can be considered GA evidence.

The continuation cache validity contract is now explicit: every entry stores
the runtime module identity and the number of live operand-stack values at the
resume boundary. Lookup requires both values to match the current activation.
The existing general Mid-tier frame-state recovery is wired into this async
entry path; a continuation guard failure therefore remains a deliberate
baseline fallback after exact frame materialization, rather than an unchecked
machine-code return.

**2026-09-15 blocking filesystem slice:** VJ now exposes first-class
`std.fs.writeAsync(path, content)` and `std.fs.listDirAsync(path)` operations in
both VM and native execution.
The worker receives copied path/content bytes, performs the blocking file
operation outside the listener owner loop, and publishes only a boolean result
on the owner loop through the bounded libuv worker bridge. Directory enumeration
uses the same boundary and publishes an owner-owned string array. The semantic
effect contract classifies both operations as async rather than blocking. VM
and native fixtures both passed with `FS_WRITE_ASYNC_OK`. This closes the
currently covered file read/write/enumeration slices only; DNS, compression,
database, cancellation, deadline, listener integration, and the complete P5
evidence gate remain open.

**2026-09-15 database execution slice:** VJ now exposes `std.db.execAsync` in
VM and native execution. It acquires a pooled file-backed SQLite connection on
the worker, prepares and executes the copied SQL there, then releases the
statement and connection on the owner callback before publishing the affected
row count. Native code generation also recognizes both `db.execAsync` and the
existing `db.queryAsync` as direct runtime entries, closing a real native-link
gap rather than leaving the async wrapper as an unresolved managed call.
`tests/misc/testDbExecAsync.vj` passed in VM and native execution with
`DB_EXEC_ASYNC_OK`. Parameterized async execution, cancellation/deadline
propagation, handler migration, and the complete P5 evidence gate remain open.

**2026-09-15 parameter snapshot slice:** VJ now exposes
`std.db.queryParamsI64PairAsync(conn, sql, first, second)`. The two scalar
parameters are copied at the owner boundary, bound on the database worker, and
published as a result handle only after owner-loop resumption. VM and native
execution share this ownership contract, and the native LLVM backend maps the
wrapper directly to its runtime entry. This closes the parameterized integer
query slice needed by the VJBlog list path; the VJBlog handler itself remains
on the synchronous route until its complete continuation chain is migrated.

**2026-09-15 real VJBlog handler migration:** the public `/api/posts` route now
uses async route registration and awaits the complete database-backed list
path. Both the normal page query and the out-of-range page correction use
worker-backed database operations; typed row projection and JSON response
publication resume on the request owner. Native HTTP verification returned
200 for `limit=1&page=1` and for `limit=1&page=99`, including the count and
replacement-query branch. This closes one real product route, not the general
VJBlog migration; detail, search, mutation, and remaining blocking repository
paths are still open.

**2026-09-15 taxonomy route migration:** the public `/api/categories` and
`/api/tags` routes now use async registration. Dynamic table and join SQL is
constructed on the owner side, the completed SQL is executed through the
existing worker-backed query path, and taxonomy rows are projected only after
owner-loop resumption. Native HTTP verification returned 200 for both routes.
Detail, search, mutation, and remaining synchronous repository paths remain
open.

**2026-09-15 generic parameter snapshot slice:** VJ now exposes
`std.db.queryParamsAsync(conn, sql, params)` as the shared parameterized query
boundary. The owner copies scalar null, integer, double, boolean, and string
values before worker submission; the worker binds only C++-owned values and
publishes the result after owner-loop resumption. VM and native execution share
the same ownership contract, and the focused fixture passed with a string
parameter. This removes the need to add one runtime entry per SQL parameter
shape. Parameterized mutation, cancellation/deadline propagation, and complete
VJBlog detail/search migration remain open.

**2026-09-15 public search continuation:** the production `/api/search` route
now uses an async handler. Both the match-count query and the paged result
query use owner-snapshotted `queryParamsAsync` parameters; result projection
and JSON publication occur after resumption. The rebuilt native VJBlog API
compiled successfully across 85 imported modules. A live HTTP response on a
provisioned database remains required for this route; mutation, cancellation,
deadline propagation, and the full P5 evidence matrix remain open.

**2026-09-15 public detail continuation:** the production post-detail route
now binds to an async handler. The slug lookup and both category/tag relation
queries use `queryParamsAsync`; result rows are projected only after owner-loop
resumption, while the legacy synchronous helper remains available for its
explicit synchronous tests. VM semantic and bytecode compilation passed, and
the full native VJBlog API (85 imported modules) compiled successfully. A live
HTTP assertion is still required after starting the rebuilt binary on a free
port; search, mutation, cancellation/deadline propagation, and the full P5
matrix remain open.

**2026-09-15 cache-hit metadata ownership correction:** the direct `vj run`
 cache-hit path no longer reads and registers every per-module bytecode
 artifact before entering the VM. The linked execution root, plus the split
 dependency image when present, is the metadata authority; per-module records
 are asynchronous cache supplements loaded by the cached graph owner. This
 removed a serialized metadata walk from warm startup. On an import-free
 fixture, the first source run still correctly performed parse, semantic, IR,
 and bytecode phases, while a later cache hit recorded no source/compiler
 phases and completed the internal startup boundary in 2.9 ms (the process
 wrapper measured approximately 110 ms). Artifact-selection, clean-process
 startup-image, and VM regression gates passed (`415/415`, `17/17`). This is a
 warm-cache correctness and latency fix; it is not a claim that an uncompiled
 source file can skip its first compilation.

**2026-09-14 raw Response predicate lowering update:** the VM now accepts an
active borrowed response capability for `headersSent` and `HEAD` detection in
the mid-tier runtime helper, and direct-graph admission no longer rejects those
supported operations unconditionally. This follows V8's separation between
feedback-selected graph regions, owner-local code publication, and
deoptimization recovery. Verification passed with `407/407` VM tests across
`17/17` build steps, ReleaseFast, the ordinary HTTP frame positive/negative
codegen check, and a linked VJBlog `64/64` HTTP 200 diagnostic with zero
deoptimizations. The observed handler graph remained at `467` nodes with a
fully consumed `512` multi-block inline budget and zero response-predicate
nodes; therefore no performance credit is claimed. The actual remaining gap is
recursive feedback-ranked cross-module wrapper inlining, not another response
hook. See
`docs/plan/evidence/vj-v8-http-response-predicate-lowering-2026-09-14.md`.

**2026-09-14 linked-image restore update:** the application runner now uses a
single metadata ownership boundary for linked and prepared images. The entry
metadata is registered exactly once by `vj_vm_load_module()`. Call-type graphs
remain immutable execution contracts and are not inserted into the public
reflection registry; their complete validation already occurs while the
deserializer appends them. This fixes a real dependency-export overwrite and
removes the runner's repeated graph validation. A ReleaseFast linked VJBlog
probe recorded `vm.load.metadata.registry=0 ms` after the fix, compared with
`29.326 ms` in the preceding local trace, while `3/3` health/posts requests
returned `200` and shutdown was not forced. The VM suite passed `407/407`
across `17/17` build steps and the runtime execution-modes contract passed.
This is a bounded startup metadata improvement, not a complete V8 heap
snapshot, first-source-compile, or GA claim. See
`docs/plan/evidence/vj-v8-lazy-linked-metadata-restore-2026-09-14.md`.

**2026-09-14 feedback admission update:** the mid-tier compiler now applies
the same feedback gate to its initial direct-graph pass and its later
`splice_branched_calls()` pass. An unobserved multi-block managed callee is no
longer imported merely because static binding resolved its identity. An
encoded direct call may enter a multi-block region only when it lies on a
feedback-dominant CFG path; one-block typed wrappers remain eligible for
bounded native fusion. The focused regressions passed, the full VM suite passed
`407/407` across `17/17` build steps, and the ReleaseFast linked VJBlog
`/api/posts` run returned `300/300` HTTP 200 responses with zero deoptimizations
and graceful shutdown. The final handler record was `62` blocks, `511` nodes,
zero generic calls, and three dynamic boundaries. This closes the cold
branched-inlining admission defect only. Continuous managed-value lowering,
resumable blocking I/O, source-free startup, the Node matrix, Linux acceptance,
and GA remain open. See
`docs/plan/evidence/vj-v8-feedback-gated-branched-inlining-2026-09-14.md`.

**2026-09-14 request-graph admission update:** request-scoped optimizing
admission no longer rejects a directly observed managed callee solely because
an earlier lightweight candidate consumed the local request credit. The
selected handler and its observed direct callees remain subject to stable
feedback, graph/resource validation, and the bounded global compiler queue;
unrelated candidates retain the ordinary request-window budget and
profitability gate. This aligns request context with V8's feedback-directed
tiering and asynchronous optimizing compile dispatcher.

The focused VM regression consumes one ordinary request credit before invoking
a selected root and still proves direct-child mid-tier publication and
execution. The full VM suite passed `407/407` across `17/17` build steps. A
ReleaseFast linked VJBlog diagnostic returned `64/64` HTTP 200 responses with
graceful shutdown; `handlePostsList` reached `mid_tier_scheduled` and
`mid_tier_compiled_async` with `467` graph nodes, `16` known calls, `3` dynamic
boundaries, and `66,088` emitted bytes. The one-round throughput result is
diagnostic only and receives no performance credit. This closes request-graph
admission ownership only; the continuous Request/Response/JSON/database
region, raw-frame entry, resumable blocking I/O, source-free startup, the Node
matrix, Linux acceptance, and GA remain open. See
`docs/plan/evidence/vj-v8-request-graph-admission-2026-09-14.md`.

**2026-09-14 VM HTTP frame type-witness update:** the linked VM owner now
recognizes its borrowed HTTP frame as the declared `Request`/`Response` type
across the interpreter, baseline, and mid-tier `TYPE_IS` paths. Previously the
native-link classifier understood the capability but `vj run` still treated
the same integer-tagged bits as an ordinary integer, so the first request
could fail before the response sink committed a response. The fix uses one
active-scope-validated witness for type checks and preserves ordinary integer
classification for stale or arbitrary values. This follows V8's separation of
stable entry identity, guarded representations, and managed recovery; it does
not bypass the source-level type operation.

The VM suite passed `407/407` across `17/17` build steps and `make release`
passed. A linked ReleaseFast VJBlog diagnostic completed `64/64` HTTP 200
responses with graceful shutdown; direct `/health` and database-backed
`/api/posts` checks also returned 200. This closes the first request
correctness boundary for the VM frame entry only. Continuous
Request/Response/JSON/database lowering, resumable blocking I/O, prepared
startup equivalence, the repeated Node matrix, Linux acceptance, and GA remain
open. See
`docs/plan/evidence/vj-v8-vm-http-frame-type-witness-2026-09-14.md`.

**2026-09-14 implementation update:** the mid-tier owner now tracks the
single-block inline budget independently from the multi-block budget. After a
published body crosses the 128-invocation single-block tier, the owner marks
the body stale and submits a bounded replacement while keeping the old body
executable. The cross-module context-free predicate also now admits the
canonical `JSON_STATIC_OBJECT_NEW_INIT_FIELDS` operation. In the linked
ReleaseFast VJBlog `/api/posts` run, the hot replacement removed the
`listSummaryPayload` managed call after changing the handler graph from 752
to 796 live nodes and the single-block budget from 256 to 512. The run
returned `300/300` validated HTTP 200 responses with zero deoptimizations and
normal shutdown. This closes a feedback replacement and JSON admission
boundary only; dynamic Request/Response fields, resumable blocking I/O, full
source-free startup equivalence, the Node matrix, Linux acceptance, and GA
remain open. See
`docs/plan/evidence/vj-v8-single-block-budget-and-json-cross-module-2026-09-14.md`.

**2026-09-12 implementation update:** linked and prepared artifact restore now
enables lazy function publication at the application-runner boundary. The
change passed the ReleaseFast build, VM suite (`390/390`), startup-image
contract, and the real VJBlog clean-launcher. It reduces restore-time closure
publication but does not receive startup or throughput credit until a
repeated apples-to-apples measurement proves it. A separate ancestor-root
deduplication experiment was rejected after the managed-call regression
showed that `PARENT_SLOT` physical aliases cannot be identified by frame or
function identity alone; the required next design is a canonical alias map
shared by root liveness and deoptimization recovery.

The compiler also now derives root-spill capacity from the graph-wide SSA
identity used by publication, counting deduplicated ancestor roots without
changing the runtime root array or recovery indices. VM and VJBlog
clean-launcher verification remain green; this is a bounded memory reduction,
not a throughput or GA claim.

The native HTTP feedback controller now follows the baseline-first contract by
default: route feedback is sampled and eligible auto-handler sidecars can tier
up during ordinary execution, while `VJ_NATIVE_HTTP_FEEDBACK_TIER=0` remains a
diagnostic opt-out. This aligns the control-plane default with V8's normal
feedback-driven tiering model; it does not claim that the managed
Request/Response/JSON/database region is optimized yet.

The 2026-09-11 linked VJBlog trace now separates baseline presence from real
optimized-handler presence: `dispatchRequestResolved` and
`dispatchMatchedTypedRouteCore` reached baseline code, while no mid-tier event
was recorded for those real handlers in the 500-request round. The next
implementation owner is real-handler feedback attribution and fixed-frame
admission across the managed Request/Response/JSON/database region. Threshold
changes alone are insufficient. See
`docs/plan/evidence/vj-v8-real-handler-tier-admission-2026-09-11.md`.

The 2026-09-13 native async investigation closed a real ABI boundary defect in
the managed fallback path. Native closure metadata previously allowed a larger
parameter count than the number of encoded parameter classes, and wider mixed
closures passed floating-point values through the integer register path. The
result was a VJBlog Promise rejection crash before the transport could commit
the 500 response. The runtime now uses one platform ABI call boundary for the
independent GPR/FP banks and stack overflow area on AArch64 and x86-64 System V,
with boxed numeric normalization before FP loading. Focused native closure,
generic async HTTP, VJBlog async HTTP, and timer/microtask checks pass. This
closes the async mixed-closure ABI defect only; it is not evidence that the
continuous Request/Response/JSON/database region or P4-03 is complete. See
`docs/plan/evidence/vj-native-mixed-closure-abi-2026-09-13.md`.

## 1. Reference source tree

The reference is the source shipped by the current Node.js release, not an
old V8-era snapshot:

- Node.js embedding and process startup: `node/src/node.cc`,
  `node/src/node_main.cc`, and `node/src/env.cc`.
- Node.js compilation cache integration: `node/src/compile_cache.cc`.
- Bundled V8 source: `node/deps/v8/src/`.
- V8 baseline execution: `node/deps/v8/src/baseline/`.
- V8 bytecode interpreter: `node/deps/v8/src/interpreter/`.
- V8 background compilation dispatch: `node/deps/v8/src/compiler-dispatcher/`.
- V8 optimizing compiler: `node/deps/v8/src/compiler/`.
- V8 deoptimization: `node/deps/v8/src/deoptimizer/`.
- V8 startup snapshot support: `node/deps/v8/src/snapshot/`.

The exact release/version mapping is recorded by the official Node.js archive:
Node.js v26.8.2 reports V8 v14.6.202.34.

Primary references:

- `https://nodejs.org/en/download/archive/v26.8.2`
- `https://github.com/nodejs/node/tree/v26.8.2/src`
- `https://github.com/nodejs/node/tree/v26.8.2/deps/v8/src`
- `https://github.com/v8/v8/tree/14.6.202`

## 1.1 V8 source-to-VJ implementation contract

The following source-level mapping is the implementation contract for this
audit. The Node.js tag is the exact shipped reference; the upstream V8 files
are used to study current implementation structure and must not be treated as
a reason to copy V8's JavaScript-specific object model or embedder APIs.

| V8 source mechanism | Relevant V8 source | VJ owner | Required VJ outcome |
| --- | --- | --- | --- |
| Bytecode dispatch and interpreter entry | `src/interpreter/interpreter.cc` | `src/vm/`, `src/bytecode/` | Start execution from validated bytecode without rebuilding source state |
| Fast baseline compilation and batch admission | `src/baseline/baseline-batch-compiler.cc` | `src/vm/`, baseline code generator | Make baseline machine code cheap enough to enter before expensive mid-tier compilation |
| Asynchronous optimizing compilation | `src/compiler-dispatcher/optimizing-compile-dispatcher.cc` | `src/vm/vm.cpp`, `src/vm/mid_tier_compiler.cpp` | Snapshot feedback immutably, compile off the listener loop, and publish only matching code |
| Runtime feedback and speculative guards | V8 feedback-vector and inline-cache paths under `src/objects/` and `src/ic/` | `src/vm/runtime_feedback.cpp` | Track target, shape, representation, miss, escape, and dependency generations at each owner call site |
| OSR and deoptimization | `src/codegen/`, `src/deoptimizer/`, tiering paths | `src/vm/`, `src/vm/mid_tier_compiler.cpp` | Translate live VJ slots precisely and resume the baseline/interpreter path after invalidation |
| CFG-based mid-tier lowering | V8 Maglev sources under `src/maglev/` | `src/vm/mid_tier_compiler.cpp` | Admit stable multi-block managed regions instead of stopping at generic-call boundaries |
| Startup snapshot and deserialization | `src/snapshot/snapshot.cc` | `src/startup/`, launcher and artifact code | Restore validated executable state without source-main semantic or code-generation work |
| Code-cache identity and embedder integration | Node `src/compile_cache.cc`, V8 snapshot/cache contracts | launcher, artifact manifest, compiler identity code | Reject stale artifacts by source graph, runtime ABI, compiler identity, flags, and CPU target |

This table is deliberately stronger than a feature checklist: every row needs
an owning implementation, a positive and negative test, VM/native evidence,
and a product measurement. A source name, a registered opcode, or a passing
unit test alone does not close the row.

The immediate implementation owner is the third and fourth rows as applied to
the real VJBlog handler graph. `handlePostsList` now reaches asynchronous
mid-tier compilation, but its measured graph still contains generic calls and
dynamic managed boundaries. The next change must lower one complete stable
Request/Response/JSON/database region with precise recovery, then prove that
the same request path remains correct after a target miss, allocation failure,
and deoptimization.

## 2. Architectural comparison

| Concern | Node.js/V8 design | Current VJ risk | Required VJ direction |
| --- | --- | --- | --- |
| Process startup | Native executable starts the runtime; startup state is restored from prebuilt runtime data where applicable. | `vj run file.vj` still pays source loading, lexing, parsing, semantic analysis, IR construction, and compilation on the critical path. | Make `run` select a validated prepared artifact first. Source compilation is a build operation, not the normal startup path. |
| Initial execution | V8 executes bytecode through the interpreter and uses a baseline tier before expensive optimization. | VJ has executable tiers, but the source-to-first-request path and tier lifecycle are still coupled. | Separate load, baseline execution, feedback collection, background compilation, and code publication. |
| Feedback | Feedback is collected during ordinary execution and consumed by compiler jobs. | VJ feedback and worker snapshots have required repeated lifetime and dependency repairs. | Use immutable, versioned feedback snapshots with explicit owner/dependency identity and bounded job admission. |
| Optimization | Optimized code is installed with assumptions and deoptimization metadata. | VJ has mid-tier and deoptimization machinery, but large managed-value regions still fail admission. | Lower stable typed values into owner-preserved slots before region admission; retain precise recovery metadata only for observable boundaries. |
| Dynamic calls | V8 specializes call sites while retaining a generic correctness path. | Request/Response, middleware, JSON, and database boundaries still create too many managed call and materialization edges. | Use fixed internal entry frames for proven signatures; materialize public objects only at actual escape/effect boundaries. |
| Blocking I/O | Node keeps the event loop responsive and completes blocking work outside the listener path. | The async recovery and listener-loop separation gate remains open. | Make every blocking database/file operation produce a resumable continuation and resume on the event loop. |
| Cache validity | Cached code/data is accepted only under matching source, runtime, compilation, and platform assumptions. | Prepared-image and linked-artifact identity has been repaired in pieces but is not yet a complete startup contract. | Define one cache key containing source/module graph, compiler identity, runtime ABI, feature flags, and CPU target. |
| Memory ownership | V8 uses precise heap metadata and controlled object materialization. | Large typed aggregates and recovery roots inflate graph size and runtime work. | Measure live executable nodes, recovery recipes, root publication, allocations, and escapes separately; optimize the owning representation. |

## 3. Root cause of the current `vj run` latency

The dominant difference is not that VJ lacks a JIT switch. The normal VJ
command currently behaves like a compiler driver plus runtime in one process.
Node starts a prebuilt native runtime and asks V8 to execute or restore already
prepared runtime representations. VJ therefore pays a fixed compilation tax
before it can expose a listener, while Node pays mostly process and module-load
cost for a small application.

Adding a JIT alone cannot remove this tax. A JIT improves hot execution after
the program has started; it does not make lexing, semantic analysis, IR
construction, and first compilation free. VJ needs both a fast prepared-artifact
startup path and a tiered runtime compiler.

## 4. GA gates derived from the reference architecture

The following gates are required before claiming Node-like runtime readiness:

1. `vj run app.vj` uses a validated prepared artifact when one exists and
   reports whether it restored or compiled.
2. A clean cold start does not execute source-main semantic or code-generation
   phases after artifact validation.
3. Baseline execution can collect feedback without blocking the listener loop.
4. Background compilation can publish code only when the module/runtime
   identity and dependency generation still match.
5. A real handler crosses Request, Response, JSON, and database operations
   without repeated public-object materialization on the hot path.
6. Blocking I/O suspends and resumes through an event-loop-owned continuation.
7. VM and native behavior match for positive, negative, allocation, failure,
   and cancellation cases.
8. VJ and Node are measured with the same application semantics at concurrency
   1, 4, 16, and 64, including cold start, warm startup, static response, and
   database response.

The compiler-side frame admission work now covers ordinary forwarding handlers
with non-frame configuration arguments. This is an implementation step toward
gate 5, not evidence that the full route has reached a continuous
Request/Response/JSON/database region.

The native-link boundary was repaired on 2026-09-11: standalone native
executables now receive an explicit weak `NotHandled` provider for VM-only
handler-entry symbols, while VM executables retain the strong handler-entry
implementation. A real VJBlog native build and route-boundary check passed.
This is link and entry-boundary evidence, not evidence that the full managed
value region or startup gates are complete. See
`docs/plan/evidence/vj-native-runtime-optional-vm-entry-link-2026-09-11.md`.

The route-helper owner-frame boundary was reduced on 2026-09-11: typed and
generic route transitions now reuse request-owned state instead of passing a
duplicated wide argument window. This is aligned with V8's separation of live
frame state from reconstructed call arguments, but the single VJ diagnostic
matrix is not a throughput claim. Evidence:
`docs/plan/evidence/vj-vm-route-helper-owner-frame-2026-09-11.md`.

## 5. Immediate implementation order

The typed database-result lowering owner has been advanced through the
owner-preserved value-slot and typed-row boundaries. It is no longer the next
implementation owner. The remaining product work must continue in this order:

1. Close the continuous Request/Response/JSON/database native region.
2. Close resumable blocking-I/O recovery outside the listener loop.
3. Close prepared startup restore with a clean-process no-source-compile proof,
   while separately reducing the unavoidable first source-entry compilation
   cost through a baseline-oriented cold compiler path.
4. Run the Node comparison matrix and publish only reproducible results.
5. Select later optimization-tier work only after the preceding gates have
   evidence.

This order follows the V8 architecture boundary: remove startup work first,
then make initial execution cheap, then optimize stable hot regions.

## 7. 2026-09-16 mixed JSON initializer boundary

The fused static JSON initializer now accepts a guarded mixture of tagged
managed values and raw `INT64` values. A per-field representation bitmap and
the precise raw-scalar root bitmap keep integers unboxed through the native
call and materialize them only at the JSON managed-store boundary. Forced
extra roots now participate in the scalar bitmap as well, closing the GC
correctness hole in this call shape. Unsupported representations reject
mid-tier admission rather than being reinterpreted.

The focused VM regression and the full `zig build test-vm` suite passed
`417/417`; ReleaseFast compilation passed. This closes one ABI boundary only.
The continuous Request/Response/JSON/database region, resumable blocking I/O,
source-free startup equivalence, complete Node matrix, Linux acceptance, and
GA evidence remain open in the order above.

## 6. 2026-09-14 tier-boundary verification

The baseline direct-call owner now resolves a missing lazy module-function
slot through the canonical VM module resolver before publishing the call-site
target. The mid-tier HTTP frame field lowering now consumes the owner-local
Request/Response field witness before the managed-object path, preserving the
exact VJ value bits without materializing a public object. Branched region
splicing also validates every cloned input, return value, and recovery-frame
reference before mutating the caller CFG; invalid candidates are discarded as
whole compile jobs.

This follows the current Node.js v26.8.2 and bundled V8 14.6.202 separation
between feedback-directed compilation, owner-thread publication, and precise
deoptimization recovery. The implementation remains VJ-specific and does not
copy V8's JavaScript object representation.

The full VM suite passed `407/407` across `17/17` build steps, and `make
release` passed. A ReleaseFast linked VJBlog `/health` run passed `512/512`
HTTP 200 responses at concurrency 1, and a populated `/health` plus
`/api/posts` run passed `300/300` validated HTTP 200 responses at concurrency
16. Both runs used the normal mid-tier, recorded no forced shutdown, and
produced no diagnostic output. The detailed evidence is in
`docs/plan/evidence/vj-v8-tier-boundary-and-http-handle-2026-09-14.md`.

This closes the three tier-boundary defects above. Prepared source-free
startup for `vj run app.vj`, resumable blocking-I/O recovery, native
optimizing-tier persistence, the complete Node comparison matrix, Linux
acceptance, and GA remain open.

## 2026-09-21 continuation post-resume stack contract

ReleaseFast reproduced a continuation mid-tier rejection at a valid
`BC_STORE_LOCAL` after an await. The parked frame had stack depth zero, while
the resume path injected the resolved await value before executing the suffix,
so the actual resume entry had stack depth one. The continuation request now
uses the post-resume depth and leaves the injected slot tagged. Focused nested,
pending, branch-merge, and multi-await tests pass, together with the artifact
selection checker. This closes one concrete continuation frame-layout defect;
the full compiler-generated frame map/root map, rejection-path coverage,
database awaits, and end-to-end Node parity remain open.

## 2026-09-21 incremental source-cache closure

The ReleaseFast startup report initially found that an implementation-only
leaf edit rebuilt the complete five-module graph. The cause was unstable cache
identity: explicit public declarations were fingerprinted through body-sensitive
semantic inference, and the first prewarm could persist an empty dependency
fingerprint before the semantic graph was fully visible.

The implementation now derives declared public API identity from source-level
signatures, resolves dependency identities after semantic-ready admission, and
revalidates the completed graph before scheduling workers. The full startup
report now passes cold source, warm source, one-module implementation edits,
five-module public-interface edits, and corrupted linked-artifact recovery.
The first cold source launch, prepared-image equivalence, continuation root
maps, blocking I/O, database awaits, and the Node comparison matrix remain
open.
