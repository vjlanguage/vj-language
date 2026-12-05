# Node-derived runtime research record

**Status:** Historical research and experiment record, dated 2026-08-27 through 2026-08-30. This file is not an implementation queue or current architecture authority. Its proposals, measurements, and acceptance gates describe the state at the dated checkpoints.

For current product routing, see [VJ current architecture](../design/vj-current-architecture-2026-11-09.md). For current runtime ownership contracts, see [HTTP runtime boundary](../design/vj-http-runtime-boundary-2026-09-28.md), [native runtime values and roots](../design/vj-native-runtime-values-and-roots-2026-09-29.md), and [execution owner convergence](../design/vj-cpp-execution-owner-convergence-2026-10-05.md). These documents also remain dated records; verify present behavior in their cited source owners.

The historical plan, acceptance batches, and experiment checkpoints are retained below as research provenance. The Node/V8 references pinned by the original investigation remain useful for mechanism research, but are not VJ implementation specifications.

---

Date: 2026-08-27

This document records mechanisms that are useful to reproduce from Node.js,
libuv, and V8, and maps them to VJ's typed language and native runtime. It is
an engineering plan, not a claim that VJ already has these capabilities.

## Primary reference set

The implementation uses the following primary documentation as mechanism
references. We copy the boundaries and invariants, not source code or text:

- Node event-loop and worker-pool guidance:
  <https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop>
- Node cluster process ownership, socket sharing, distribution, and restart:
  <https://nodejs.org/api/cluster.html>
- Node worker-thread message transfer and failure lifecycle:
  <https://nodejs.org/api/worker_threads.html>
- libuv event-loop and handle/request design:
  <https://docs.libuv.org/en/v1.x/design.html>
- libuv worker-pool contract:
  <https://docs.libuv.org/en/latest/threadpool.html>
- V8 hidden classes and fast properties:
  <https://v8.dev/docs/hidden-classes> and <https://v8.dev/blog/fast-properties>
- V8 baseline and optimizing tiers:
  <https://v8.dev/blog/sparkplug> and <https://v8.dev/blog/maglev>
- V8 tiered compilation and hot-code replacement:
  <https://v8.dev/docs/wasm-compilation-pipeline>
- V8 JSON and tagged-value representation work:
  <https://v8.dev/blog/json-stringify> and
  <https://v8.dev/blog/pointer-compression>
- Current Node.js source pin used for this plan: Node.js v26.9.0 bundles V8
  14.6.202.34; the vendored source tree is
  <https://github.com/nodejs/node/tree/v26.9.0/deps/v8/src>.
- Direct V8 source references at the same engine line are
  <https://github.com/v8/v8/blob/14.6.202/src/execution/tiering-manager.cc>,
  <https://github.com/v8/v8/blob/14.6.202/src/baseline/baseline-batch-compiler.cc>,
  <https://github.com/v8/v8/blob/14.6.202/src/compiler-dispatcher/optimizing-compile-dispatcher.cc>,
  and
  <https://github.com/v8/v8/blob/14.6.202/src/deoptimizer/deoptimizer.cc>.

## Reference mechanisms

| Reference mechanism | What it buys Node | VJ adaptation | Current state |
|---|---|---|---|
| libuv one event loop per owner thread | Non-blocking network I/O with a simple callback ownership rule | One VJ event-loop owner per worker, with explicit cross-thread wakeups and bounded queues | Transport and current HTTP server state enforce the single owner; full listener/request-frame integration remains open |
| libuv worker pool | Keeps blocking filesystem, DNS, and user work off the I/O loop | Stable VJ worker-pool API with cancellation, completion-on-owner, deadline, and saturation policy | Shared bridge has owner completion, deadline cancellation, and bounded admission metrics; backend and listener integration remain open |
| Node next-tick and microtask checkpoints | Deterministic callback ordering between turns | Define VJ task queues and drain points for Promise/async continuations | Promise/async resume exists; complete fairness and starvation contract remains open |
| V8 hidden classes (Maps) | Object shapes become stable identities for fast property access | Add immutable VJ shape IDs and field offsets to typed aggregate descriptors; invalidate only when a shape actually changes | `Request` reads now have a compiler-visible checked frame accessor ABI; the accessor still reads dynamic-object storage, so fixed slot layout and mutation invalidation remain open |
| V8 inline caches | Reuse a proven receiver shape/call target instead of repeating generic lookup | Monomorphic then small polymorphic caches for field access and callable dispatch, with miss validation | Initial thread-local callable/handle caches exist; no generated inline field loads yet |
| Sparkplug/Maglev/TurboFan tiers | Fast baseline code, medium-cost optimization, and high-quality hot code | VJ baseline native lowering, parameterized native tier, then profile-guided specialization/deoptimization | AOT LLVM and a signature-described parameterized JIT entry exist, but the current tier rejects real Express functions with managed values or runtime calls. A bytecode-linear, interpreter-frame-compatible baseline compiler remains open |
| V8 tagged values and pointer compression | Compact value transport and cheap small-integer representation | Keep one-word VJ values, but specialize primitive/typed aggregate paths and avoid repeated box/unbox boundaries | NaN-boxing exists; Request/Response/JSON still cross generic runtime boundaries frequently |
| V8 generational/incremental GC | Cheap short-lived allocation and bounded pause behavior | Per-worker young allocation region plus explicit promotion/escape rules for request values | Generational GC exists in the VM; native request ownership is still largely ABI-managed |
| Node worker_threads / cluster boundary | Parallel CPU work or multiple event-loop owners | Process/worker topology with no shared mutable VJ heap; messages use owned transfer buffers | Multi-core scaling and failure/restart contract remain open |
| Node startup separation | Load already-built JS/runtime state before serving | Native/bytecode artifact starts without source graph compilation; development service remains separate | Native artifact path exists; startup and cache contracts remain open in Matrix |
| Node portable/read-only compile cache | A build-time cache can be shipped, relocated, and consumed without runtime writes | Authenticate the installed semantic/aggregate pack before serving; keep mutable development cache outside the published artifact | `vj run --check-installed-module-pack` validates compiler identity, semantic-pack integrity, and aggregate bytecode before VJBlog starts; a failed check rebuilds the product artifact once |
| libuv handles versus requests | Long-lived ownership is separated from one-shot operation state; completion can safely reclaim request memory | Split VJ listener/frame ownership from per-request operation records and make completion the only recycle point | `VjPendingRequest` ABI exists; request-frame recycling is not yet the owning abstraction |
| libuv stream and backpressure contract | Reads/writes are incremental and writable readiness controls producer pressure | Add bounded response buffers, explicit writable state, and a commit result that can suspend/resume the owner | Response writes are buffered and synchronous at the framework boundary; backpressure is not a public VJ contract |
| V8 code cache and startup snapshot | Parsing/compilation work is reused across process starts and embedding contexts; a startup snapshot additionally restores build-time initialized state through a deserialize entry point | Persist validated VJ module/link artifacts and add a capability-specific startup image containing only relocatable runtime/module state and required application initializers | Bytecode/module pack exists for development and release admission; a VM/runtime startup image is still open |
| V8 feedback-directed tiering | Hot functions become optimized from observed types and call targets, while cold code stays cheap | Record per-route call/shape feedback and specialize only stable native entries with deoptimization metadata | AOT LLVM and ABI metadata exist; feedback-driven in-process specialization is open |
| V8 idle-time and GC observability | Runtime work can be scheduled against event-loop idle budget and pauses can be explained | Expose owner-loop idle time, allocation debt, promotion, and pause counters as one diagnostic stream | Runtime counters exist in separate probes; no unified loop/GC budget contract |

## Architecture decisions to implement

### Research-derived non-negotiable invariants

The references below are used for mechanism extraction, not source-code
copying. Each mechanism is accepted only when VJ has a directly measurable
invariant. A faster isolated function, a larger batch size, or a successful
API smoke test is not evidence for any of these invariants.

| Mechanism family | Reference invariant | VJ implementation invariant | Required evidence |
|---|---|---|---|
| Event-loop ownership | One loop owns its handles and network I/O; cross-thread access is explicit | A request, its transport handle, and its response commit have one owner; worker completion is posted back to that owner | c1/c16/c64 load, event-loop lag, no cross-owner writer access, graceful stop |
| Handle/request lifetime | Long-lived handles are distinct from one-shot requests; request memory is reclaimed only after completion | `ListenerHandle`, `RequestFrame`, and `CompletionRecord` are separate types; exactly one terminal completion releases each frame | abort, timeout, keep-alive reuse, shutdown drain, ASAN/UBSAN ownership run |
| Event loop versus worker pool | Network callbacks remain small; blocking or CPU-heavy work is queued separately and completion returns to the loop | The HTTP loop never executes blocking filesystem/DNS/compression work; bounded queues apply backpressure before allocation grows | CPU-bound isolation, queue saturation, generic cancellation/deadline bridge, backend deadline propagation |
| Baseline-to-optimizing tiers | V8 uses cheap baseline code first, then feedback-guided optimized code with deoptimization | VJ records call-target/shape feedback at the real handler call site, installs a compatible tier, and proves fallback/deopt | warm-up curve, compile cost, post-tier throughput, deopt correctness |
| Shapes and inline caches | Stable object maps turn repeated property lookup into a guard plus offset load | Request/Response frame shapes are immutable per route plan; misses validate and update, never reinterpret an interface value | mono/poly shape tests, mutation invalidation, generic/interface parity |
| Representation selection | Known primitive representations stay unboxed across optimized regions | Primitive route fields and response status/length use typed slots; boxing occurs only at a declared managed boundary | allocation count, boxed-value count, JSON and error parity |
| Generational lifetime | Most temporary values die young; collection should focus on young state | Request-local values use a bounded request arena and promote only when returned, stored, or made async | per-request allocation, promotion, GC pause, escaped-root stress |
| Streams and backpressure | Network writes are incremental and producer pressure is observable | Response commit has writable/pending/completed states; a handler cannot outrun a bounded transport buffer | slow reader, large body, chunked response, abort, memory ceiling |
| Multi-owner scaling | Independent loops/workers scale through explicit distribution and isolated state | Worker VJ heaps are not shared; messages use owned transfer records; session state has an explicit shared policy | c1/c16/c64 scaling, worker failure/restart, distribution skew |
| Startup reuse | Parsing/compilation is separated from serving and reusable artifacts are invalidated safely | Production startup consumes a target- and ABI-validated artifact; development rebuild is not on the serving path | cold/warm spawn-to-listener, artifact invalidation, clean install |

### Startup-image contract extracted from Node/V8 — 2026-08-30

Node's on-disk compile cache and V8's startup snapshot are different mechanisms
and must not be conflated. The compile cache reuses compiled module code and is
optional; the startup snapshot runs an initialization program at build time,
serializes the resulting isolate state, and invokes a configured deserialize
entry point when the final process starts. Runtime resources that cannot be
serialized directly are reconstructed by that entry point. V8 also supports
lazy deserialization so cold objects need not be materialized merely because
they belong to the snapshot.

VJ's next artifact therefore has two explicit layers: the existing authenticated
semantic/bytecode pack, which is a relocatable compile artifact, and a versioned
startup image containing only immutable, capability-selected module metadata,
builtin tables, precomputed route/module state, and relocatable references. It
must not contain raw process pointers, GC addresses, file descriptors, sockets,
mutexes, or request state. A dedicated build phase will emit the image after
validating compiler/runtime ABI, capability mask, source/dependency fingerprints,
and target triple; a deserialize-main hook will recreate owner-loop handles and
other process-local resources. The image must preserve lazy function
materialization rather than serializing every managed function object.

Acceptance requires a clean-process restore with no source parse, semantic
analysis, or dependency initializer replay, followed by the existing HTTP and
invalidation gates. Until that evidence exists, the module pack remains a
compile cache and receives no startup-snapshot performance credit.

These invariants explain the current plateau. Existing changes mostly reduce
work inside one boundary, while each request still crosses the transport
queue, managed-value graph, generic handler ABI, and response commit boundary.
Until those boundaries become continuous and owner-local, more field caches
cannot produce a Node-class result.

### Plateau diagnosis and metric separation — 2026-08-28

The current gap is not one slow instruction. Previous slices improved native
transport, route lookup, baseline entry, direct leaf calls, and loop OSR, but
ordinary VJ source handlers still execute through boxed `VjValue` operations,
generic builtin/call boundaries, child activations, and dynamic aggregate
storage. Baseline OSR can therefore make one numeric loop dramatically faster
without materially changing an Express request that repeatedly leaves the
compiled region. The missing unit is a feedback-driven optimizing region with
representation selection, stable-call inlining, exact frame reconstruction,
and escape analysis.

Startup must be treated as a separate architecture. A controlled second
`zig build -Doptimize=ReleaseFast` on 2026-08-28 found the module cache fully
reused (`55/55`) while `modulePackEntry.vj` still spent `323.25 ms` in semantic
analysis and `74.78 ms` loading the cache after `98.26 ms` of planning. The
build also regenerated ReleaseFast native stdlib bitcode/object output. These
numbers belong to the launcher/build lane, not the already-started server's
listener latency. They explain why a development command that builds and then
runs feels slow even when the packaged runtime is much faster.

All future performance evidence must therefore report four non-substitutable
lanes:

1. launcher/build time, including native artifact and module-pack work;
2. source-process spawn to listener, with compiler/cache phases itemized;
3. packaged-process spawn to listener, with no source compiler work;
4. steady-state request execution after an explicit warm-up policy.

No result in one lane closes another. The startup root fix is to stop invoking
unchanged semantic/native build work from the normal development serve path
and to consume authenticated prebuilt artifacts in production. The throughput
root fix is the optimizing tier described above; adding more baseline syntax
patterns or isolated caches is not accepted as a substitute.

The first launcher/build correction is now executable rather than documentary.
Local VJBlog startup deterministically selects Debug when Debug and ReleaseFast
both exist. An unchanged compiler-service refresh returns the already-linked
artifact without module materialization, relinking, or manifest publication,
and service restart validates that artifact before deciding to produce it.
This removes repeated producers from the normal development serve path; it does
not close packaged startup or request-execution competitiveness.

### Repeated cold/warm attribution checkpoint — 2026-08-29

A fresh two-round API listener run with the same temporary cache measured
`7,682.8 ms` to readiness on the cold round and `416.2 ms` on the warm round;
both rounds completed 30/30 requests with status 200. The cold trace rebuilt
all 51 application modules (`6,021.9 ms` worker compilation, `12,210.3 ms`
overlapping IR time, and `1,198.8 ms` bytecode time). The warm trace loaded the
linked image in `141.8 ms` and performed no source compilation. Throughput was
`217.9 req/s` cold and `216.0 req/s` warm, so cache removal improves startup but
does not improve the managed request path.

This closes the attribution question for the current plateau: startup and
steady-state are separate owners. The next implementation must package the
application's validated aggregate image for production and then lower the
managed handler graph (request materialization, dynamic calls, and JSON
construction) as one owner-local optimizing region. More isolated route,
argument, or inline caches are not accepted as evidence of closure. Formatter
remains an independent lane and was not run.

### Native-tier negative-control checkpoint — 2026-08-29

The same real listener workload was repeated with
`VJ_VM_NATIVE_TIER=1`. It reached readiness in `13,485.0 ms`, completed all
30 requests successfully, and measured only `158.4 req/s`; the interpreter/
cached-bytecode control measured `217.9 req/s` cold and `216.0 req/s` warm.
Shutdown was forced after two seconds because direct-run module-cache
finalization was still compiling the dependency graph. The trace explains the
regression: persisted bytecode does not carry compiler-owned IR, so native-tier
promotion falls back to recompiling dependencies, while the actual Express
handler graph still crosses generic managed activations. This is a rejected
configuration, not a performance claim. The owning fix is an IR/code-cache
sidecar with safe frame reconstruction plus a continuous managed hot region;
the environment flag must not be treated as a substitute for either.

### Lazy native-IR provider checkpoint — 2026-08-29

The first root-cause slice for that negative control is now implemented. VM
configuration exposes an owner-thread IR provider; a deserialized module asks
it for compiler-owned IR only when a function actually reaches native-tier
promotion. The old startup path that rebuilt every dependency's IR was removed.
The provider retains the compiled module IR on the already-loaded bytecode
module, so the promotion controller keeps its existing ownership and safety
checks.

On the same 30-request, concurrency-16 VJBlog listener workload, the lazy
provider reached readiness in `9,840.8 ms`, completed 30/30 requests, measured
`164.8 req/s`, and shut down cleanly in `27.1 ms`. The prior eager path took
`13,485.0 ms`, measured `158.4 req/s`, and required forced shutdown while
dependency finalization was still compiling. This proves the startup/cleanup
regression is fixed, but the request path is not yet competitive: the next
owner is a persistent IR/code-cache sidecar and a continuous managed hot
region, not another tier flag.

### Native-tier production-link checkpoint — 2026-08-29

The production application runtime was missing `VJ_NATIVE_TIER_LINKED`, even
though the focused VM test runtime defined it. Consequently
`VJ_VM_NATIVE_TIER=1` was accepted by the CLI while the promotion controller
and its trace hooks were compiled out of the runtime actually used by
`vj run`. The build owner now defines the macro for both the application
runtime and focused VM runtime. The corrected
`make check-vj-native-tier-promotion` gate passes and observes both a
successful `hotValue` promotion and the expected managed-ABI rejection.
The gate's source-path assertion also accepts installed-pack materialization,
which is a valid source-to-retained-IR route and does not require the old
`Phase 3` banner.

### VJBlog lazy-IR and managed-ABI checkpoint — 2026-08-29

The cached VJBlog listener was repeated after restoring the entry source
identity and selecting the full compiler-owned source graph when native tier is
explicitly enabled. The provider now runs successfully: the previous
`retained_ir_module_missing` reason disappeared. The real listener still
rejected 18 hot stdlib functions, split between `managed_parameter_type` and
`managed_return_type`, because those functions cross the managed-value ABI.
The same 30-request c16 workload reached 30/30 HTTP 200 responses but measured
`18,385.7 ms` to readiness, `77.1 req/s`, and p95 `309.8 ms`; the preceding
diagnostic run measured roughly `9,000 ms` readiness and `163.7` req/s. The
lower result is expected for this diagnostic run: native-tier promotion now
performs real source/IR work, then correctly refuses code that cannot be
represented by the current scalar-only tier. No native-tier throughput credit
is assigned.

This closes the IR-availability diagnosis and identifies the next owning
boundary: a V8-like optimized region cannot be obtained by compiling isolated
stdlib helpers while Request/Response/JSON values remain managed. The next
implementation must introduce a stable typed frame/value ABI for the actual
route region, then prove promotion and deoptimization on a real VJBlog route;
more cache flags or isolated helper promotion will not close the gap.

### Published-pack admission checkpoint — 2026-08-29

Node's module compile-cache contract distinguishes a portable cache from a
read-only build-time cache: an application may consume a shipped artifact
without needing to generate cache state at startup, while an unusable entry
falls back safely. VJ now applies the corresponding admission rule to the
published module-pack unit. `vj run --check-installed-module-pack` verifies the
semantic-pack envelope, the current compiler producer identity (or a relocated
binary's content fingerprint), and the referenced aggregate bytecode before a
launcher serves traffic. `scripts/product/vjblog/resolve_local_artifact.sh`
runs this check and invokes `zig build` only after a failed validation.

This is not a VM startup snapshot. It prevents a development test rebuild from
leaving the adjacent installed compiler newer than its semantic/aggregate pack,
which previously caused the correct but expensive source-rebuild fallback on
the next VJBlog launch. The check is fail-closed and measured approximately
70 ms for a 388 KiB semantic pack plus a 472 KiB aggregate on the current
macOS development artifact. The mutable application cache remains outside the
published artifact and is safe to remove and regenerate.

### Compiler-service artifact identity checkpoint — 2026-08-29

The development compiler service now follows the same artifact-consumption
principle. Reuse is bound to a SHA-256 identity over the selected `vj` CLI and
its separately loadable LLVM backend, rather than to a PID and command line
alone. A missing or mismatched identity stops the owned service and starts a
new one before refreshing the module graph. This prevents a long-lived service
from compiling with a stale backend after a local runtime rebuild.

`check-vjblog-fast-launcher` proves four real launches: a warm service reuse,
an unchanged linked-bytecode reuse, replacement after a deliberately stale
identity record, and recovery after termination. The replacement retains a
valid linked bytecode artifact; identity validation does not force source
compilation when the artifact itself remains admissible. This closes only the
development service boundary. A release package still needs one unified
runtime/pack manifest and platform acceptance.

### 1. Stable aggregate shapes

Every typed VJ aggregate used by a hot path receives a stable shape identity,
field count, field offsets, and value-category metadata. Construction follows a
canonical field order. Dynamic object mutation creates a new shape rather than
silently changing the meaning of an existing typed shape.

The native field ABI must expose a checked slow path and a shape-checked fast
path. The fast path is valid only when the receiver shape ID and field index
match; a miss returns to the checked path and updates the worker-local cache.
No raw pointer shortcut may bypass lifetime, ownership, or type validation.

### 2. Parameterized native tiers

The native tier now supports fixed-arity functions with signature metadata and
uses a minimal runtime ABI for JIT modules. Runtime calls are declared from the
same checked builtin contracts used by AOT lowering, and referenced symbols are
mapped to the loaded process runtime. This removes the old all-or-nothing
choice between an unsafe process-wide declaration table and a self-contained
JIT module. It is a foundation, not HTTP completion: Express handlers still
cross the owned Request/Response aggregate and generic callable boundaries.

The next step is a two-argument request/response entry contract whose arguments
are owner-local frames, followed by direct response commit.

Promotion requires stable call-target and argument-shape profiles. The tier
must deopt or fall back when a call target, argument category, or aggregate
shape changes. Promotion and deoptimization are observable in the diagnostic
artifact and must be tested in VM/native parity fixtures.

### 3. Request execution plan

Compile the maintained Express route graph into a worker-local dispatch plan:

1. transport parses bytes and publishes an owned request record;
2. the owner resolves method/path using an indexed route table;
3. a monomorphic route entry invokes the parameterized native handler ABI;
4. Request/Response values stay in the request arena until the response is
   committed;
5. only escaped values are promoted to the general runtime ownership system.

This is the VJ equivalent of combining libuv's ownership rule with V8's shape
and call-target specialization. It must preserve middleware order, async
continuations, cancellation, error propagation, and response backpressure.

### 4. Worker and event-loop topology

Use one event loop and one request owner per worker. Cross-thread work enters a
bounded MPSC queue and wakes the destination loop. Filesystem, DNS, compression,
and explicitly marked CPU work use a worker pool; completion is always delivered
to the originating owner. Worker count, queue limits, cancellation, shutdown,
and state-sharing rules are public contracts.

### 5. Execution order for the next implementation

The next implementation is ordered by dependency rather than by the easiest
benchmark improvement:

1. Define the owner-local `RequestFrame` and `ResponseSink` ABI, including
   shape identity, borrowed transport slices, managed promotion, cancellation,
   and one terminal completion.
2. Generate or install a route execution plan that invokes a fixed handler
   entry against those frames without constructing the public aggregate first.
3. Add a request arena and escape/promotion accounting around that plan.
4. Add per-worker loops and bounded transfer queues only after the frame and
   response ownership contract is independently correct.
5. Add feedback-directed tiering to the same handler entry; do not promote the
   current generic `Request`/`Response` path and call that completion.

This is the VJ translation of the Node/libuv/V8 division of concerns: libuv
owns readiness and handles, the application loop owns callbacks, and V8
specializes hot code using observed representations. It is also the first order
that can remove the measured approximately 2.2 ms owner-thread dispatch interval
instead of merely moving its work between representations.

## Historical execution batches (2026-08-27)

| Batch | Deliverable | Gate |
|---|---|---|
| NDVJ-01 | Shape descriptor and checked/fast field ABI | VM/native parity, mutation invalidation, invalid-handle safety |
| NDVJ-02 | Parameterized native entry ABI for two-argument handlers | Handler promotion, deoptimization, closure rejection, error/ownership parity |
| NDVJ-03 | Request arena and escape/promotion accounting | HTTP correctness, allocation/GC profile, no leaked request roots |
| NDVJ-04 | Indexed route plan and monomorphic dispatch | Route/middleware conformance plus c16 and c64 real listener workloads |
| NDVJ-05 | Per-worker event loop and bounded cross-thread queues | Fairness, cancellation, overload, graceful restart, failure isolation |
| NDVJ-06 | Node-derived benchmark suite | Same hardware, payloads, Node version, raw artifacts, repeated statistics |
| NDVJ-07 | Startup image and lazy capability closure | Cold spawn-to-listener measurements, initializer attribution, cache invalidation, no optional capability leakage |
| NDVJ-08 | Stream ownership and backpressure | Slow-reader/large-body workloads, bounded memory, cancellation, writable-resume ordering |
| NDVJ-09 | Feedback-directed route tiering | Warm-up threshold, stable-shape specialization, deoptimization, VM/native parity |
| NDVJ-10 | Bytecode-linear baseline native compiler | Single-pass bytecode lowering, interpreter-compatible frames, builtin/runtime calls, compile-cost budget, debugger/profiler/exception parity |
| NDVJ-11 | VM-realm libuv ownership | One `uv_loop_t`, handle registry, wakeup handle, task registry, and teardown path per VM realm; host-only compatibility realm remains explicit |
| NDVJ-12 | Multi-realm lifecycle and scaling proof | Destroying one VM cannot cancel another VM's timer/work/socket; c1/c16/c64 owner-loop scaling, restart, cancellation, and leak checks |

These batches record the original research plan; they are not current work order.

## Evidence baseline

### Interpreter dispatch and direct-call root-cause checkpoint (2026-08-28)

The VM had two connected execution-engine defects hidden behind earlier local
optimizations. First, the existing `BC_CALL_W` instruction was understood by
the linker, metadata tables, and debugger, but ordinary local calls were still
emitted as `LOAD_GLOBAL + BC_CALL`, and the interpreter had no complete direct
execution contract. Closure-free local calls now emit `BC_CALL_W`, module load
materializes an indexed closure table, and call frames carry an explicit return
slot so direct calls do not insert a fake callee or move the argument vector.

Second, the computed-goto `VJ_DISPATCH()` macro wrapped `continue` in its own
`do/while(false)`. The statement continued that inner loop and then fell
through into the next opcode label instead of returning to instruction fetch.
A focused direct-call test exposed the failure when `const_i8 42` treated its
operand as the next opcode. The macro now continues the interpreter loop
directly. The direct-call test covers a real one-argument function and returns
`42`; VM tests pass `82/82`, bytecode tests pass `44/44`, C++20 VM tests pass
`181/181`, module tests pass `60/60` plus `35/35`, linker diagnostics pass
`25/25`, and the dedicated VM/native parity workload passes. Formatter remains
an independent lane and was not run.

These correctness and dispatch changes do not close the product performance
gap. The same instrumented ReleaseFast finite VM workload remained within
measurement variance at `473.5 ms`, while its function-time table still
reported every function as `0.00 ms`; function-duration instrumentation is an
open observability defect. The stronger end-to-end result is a three-round
ReleaseFast c16/4200 HTTP run: Node Express averaged `40,455.1 req/s`, VJ
source Express `5,087.9 req/s`, and VJ native Express `56,179.5 req/s`. Warm VJ
source readiness was `28.95/28.15 ms`, versus Node's `57.63/57.51 ms`.
Therefore warm startup and transport are no longer plausible explanations for
the approximately eightfold source gap.

The current native tier is also not connected to the product hot path. Its
eligibility gate rejects functions containing `IR_CALL`, managed aggregate or
pointer values, closures, and other non-scalar ownership before compilation is
scheduled. The gate now emits a structured `rejected` event rather than
silently returning. Direct source execution also retains its entry IR when the
tier is enabled. `make check-vj-native-tier-promotion` proves `hotValue`
scheduled and promoted at 1,000 calls and `managedValue` rejected at 1,000
calls with `managed_return_type`; one fresh sample compiled in `9.118 ms` and
recorded approximately `552,387 calls/s` for the 100,000-call steady sample.
Real Express handlers remain rejected for managed/runtime-call reasons. The
next execution-engine batch is not a lower threshold: it is `NDVJ-10`, a
Sparkplug-derived non-optimizing compiler that lowers validated bytecode in a
linear pass, preserves interpreter-compatible frames, and calls shared runtime
builtins. Feedback-directed SSA specialization, representation selection, and
deoptimization remain the later `NDVJ-09` layer.

### NDVJ-10 first implementation checkpoint — 2026-08-28

The first baseline compiler slice now exists in `src/vm/baseline_compiler.cpp`.
It decodes and validates a function's bytecode control-flow graph, operand-stack
depths, and branch targets before emitting W^X host machine code directly for
arm64 and x86_64 on macOS/Linux. It does not build an IR or invoke LLVM.
Primitive constants, local movement, return, guarded 48-bit integer addition,
all six integer comparisons, forward branches, and negative backedges are
direct machine operations. Direct opcodes keep the slot base and stack top in
registers and synchronize them only at shared-runtime boundaries. The VM
compiles eligible closure-free functions at 32 calls and uses the interpreter's
`VjValue` slot representation and, for interpreter-originated calls, the same
value-stack window. Unsupported bytecodes fail closed to the interpreter.

Execution telemetry exposed that the first performance measurements were
invalid: every compiled entry immediately bailed out with
`call_stack_overflow`. `VjStack` embeds a `VjCallStack`, but `vj_stack_init`
had never initialized its `max_depth`; the interpreter's separate frame-push
path bypassed that invariant and masked the defect. The stack owner now
initializes and consistently enforces the shared maximum. Baseline bailout also
restores original arguments before interpreter retry, so a failed guard cannot
leak partial machine-code mutations.

`make check-vj-baseline-tier` proves real source linear, branch, and backedge
functions compile at 32 calls and execute compiled code. Exact PC checkpoints,
VM-stack-backed resumable frames, tri-state tier outcomes, and indexed
`BC_CALL_W` are now implemented. A boxed-range guard resumes at the failing
opcode with one deopt, no bailout, and no entry restart. The latest VM tests
pass `92/92` on arm64 macOS and x86_64 Linux; C++20 runtime passes `3427/3427`,
and native
pipeline passes `273/273`.

Correctness has measurable cost. The current alternating 15-pair leaf result is
`731.108 ms` interpreter versus `536.520 ms` baseline (`1.382x` paired median).
The earlier `10.661x` backedge result predates per-guard checkpoints and is now
historical evidence. Product tracing exposed the larger issue: only 5
Express-path functions compiled while 117 were rejected. Exact opcode reasons
identified dynamic calls, object access, and string creation. Supporting
dynamic `BC_CALL` through the generic C++ callable boundary raised coverage to
48 functions but regressed a single-round c16/300 source result from about
`3,549` to `2,630-2,695 req/s`, so that path was removed. The required next
mechanism must stay inside the machine tier. That boundary is now implemented:
an installed baseline/native closure is invoked directly, while a miss
deoptimizes at the call opcode before executing the callee. Synchronous native
builtins use a narrow arity/context/error path; an activation that can park
`await` deoptimizes before the native call. VM tests prove both tier-to-tier
execution and exactly-once native side effects, passing `92/92` on arm64 macOS
and x86_64 Linux; C++20 runtime passes `3427/3427`, and native pipeline passes
`273/273`. A five-process trace then recorded 240 compiled events, 235 complete
executions, and only 15 deoptimizations. The remaining dominant rejection
reasons are `S_NEW` (165) and `O_GET` (130). Repeated c16/300 source results
remain noisy around `5.0-5.4k req/s`, so this is an architecture/correctness
closure rather than a claimed product throughput win. The tier remains opt-in
through `VJ_VM_BASELINE_TIER=1`.

The full native-pipeline rerun then exposed stale-bytecode acceptance rather
than a fresh-code re-export failure. `testReexportContract.vj` passed with
`VJ_RUN_CACHE=0` but failed through an older split image after the compiler and
VM changed. The manifest claimed a launcher/core compiler identity, while the
implementation selected only the adjacent core library; CLI-owned codegen and
runtime changes could therefore leave the selected producer unchanged. Cache
ABI 22 now invalidates pre-correction images, and both exact identity and full
content authentication compose the launcher and adjacent core library. The
fresh ABI-22 run exposed a second owner defect: split materialization treated
every non-entry module as if the installed aggregate owned it, and the manifest
dependency graph recorded imports but omitted re-export edges. Project-local
modules now retain executable images, import and re-export edges share one
dependency graph, and aggregate plus local initializers execute dependency-first
without duplication. Cold materialization and the following cache hit both pass
`testReexportContract.vj`; the full native pipeline passes `273/273`. This is
part of execution-engine correctness: bytecode is not reusable when the code
that emits or interprets it has changed, and a portable image is not executable
unless its complete language-level module graph is preserved.

### General-path root-cause checkpoint (2026-08-28)

The next optimization unit is the request execution model, not another
response-shape recognizer. A one-round ReleaseFast c16/600 diagnostic measured
the compiler-owned shape plan at `40,427.6 req/s` against Node Express at
`19,158.5 req/s`. With the native route plan disabled, the same VJ executable
measured `9,264.3 req/s` against Node Express at `17,928.9 req/s`. These are
diagnostic samples rather than release thresholds, but the paired VJ lanes
share the transport, executable, payloads, and host and therefore isolate the
framework execution boundary.

`VJ_HTTP_PROFILE=1` made that boundary concrete. The planned lane spent about
`0.001 ms` in dispatch. The general aggregate lane spent about `0.064 ms` and,
over 600 measured requests, destroyed 25,797 boxed values, 2,200 arrays, and
5,000 objects: approximately 43 boxed values, 3.7 arrays, and 8.3 objects per
request. In contrast, Express Router passes the same `req` and `res` objects
through its layer stack and invokes the selected function directly; it does
not rebuild a public request aggregate for each matching middleware.

The current VJ general path still constructs a new 19-field `Request` for each
matching global middleware, creates continuation closures, performs dynamic
array lookup and fixed-arity dispatch, repeatedly probes transport response
state, and may construct another route request/response context. The runtime
then accounts and destroys the resulting managed graph at request-scope end.
This is the root cause of the remaining ordinary-route gap. The transparent
`next()` plan proves that frame-local execution is viable, but eliding a no-op
middleware is not a replacement for a frame-native middleware machine.

The required architecture is one owner-local request context shared by route,
middleware, error, and response stages. Middleware entries return an explicit
decision (`continue`, `responded`, `error`, or `pending`) against that context.
Public `Request` and `Response` views are materialized lazily only when code
escapes the maintained frame contract. Unsupported or polymorphic behavior
must enter one checked slow path; it must not cause every normal request to
start in the old aggregate graph.

The first decision-machine slice is now implemented. The compiler emits typed
middleware sidecars for exact synchronous `next()`, `sendText(...)`, and
`next(createHttpError(...))` bodies. The native route plan executes ordered
global and route middleware against the same request frame, stops after a
committed response, and converts the verified error decision into the normal
development error body. Only an unsupported decision or shape enters the
canonical aggregate dispatcher. This work also removed a duplicate-dispatch
defect where a planned aggregate handler could run directly and then run a
second time through the full app dispatcher.

The real-listener gate covers continue, response short-circuit, synchronous
error, route order, and the aggregate fallback. The 273-test ReleaseFast native
pipeline passes. A c16/600 diagnostic measured the native middleware lane at
`27,132.2 req/s`, versus Node Express middleware at `17,480.7 req/s`; native
dispatch averaged `0.002 ms` and request-scope destruction stayed at zero for
boxed values, arrays, and objects. This is a one-round implementation
diagnostic, not a release threshold. Conditional continuation, Promise
rejection/`pending`, mounted routers, parameters, streaming, abort, and slow
readers remain open.

The same run makes the remaining startup gap explicit. The already-compiled
native listener reported `3.244 ms` from runtime start to listener readiness,
while the source-development lane required `2,778.6 ms` to become HTTP-ready.
The source lane also measured only `3,715.0 req/s`. VJ therefore no longer has
one undifferentiated "HTTP is slow" problem: its compiled listener and proven
frame path are competitive, while source startup still pays compilation and
the unsupported framework path still pays dynamic aggregate execution. Work
must target persistent compilation artifacts, dependency/code caches, and
general-path lowering rather than repeatedly optimizing the listener core.

The source-startup audit then separated cold compilation from a real cache
hit. In one isolated cache, the old first run synchronously compiled all 28
modules into the incremental graph and reached HTTP readiness in `2,442.3 ms`;
the second process loaded the linked bytecode in `5.80 ms` and reached HTTP
readiness in `55.2 ms`. VJ therefore already had the equivalent of Node's
versioned on-disk compile cache, but ordinary cold `run` incorrectly blocked
the current process on construction of future watch/incremental state.

Ordinary `run` is now entry-first: a missing or stale linked entry is compiled,
persisted, and executed directly, while the per-module graph remains
watch-owned state. The same isolated middleware application reached readiness
in `1,073.6 ms` cold and `53.6 ms` warm. The cold improvement is approximately
56% against the measured full-graph baseline, while warm behavior is retained.
This does not close the Node cold-start gap: semantic analysis, whole-entry IR,
and bytecode generation still cost about `210 / 587 / 225 ms` in the sample.
The next architecture unit is a build-distributed, versioned stdlib/compiler
snapshot or precompiled module pack, followed by content-addressed incremental
entry lowering.

A direct source-versus-artifact replay makes the boundary quantitative. The
29-module Express fixture completed from source in `1,040.3 ms`, including
`207.5 ms` semantic analysis, `576.1 ms` whole-entry IR, and `235.3 ms`
bytecode generation. Its already-linked `.vjbc` reached `listener.ready` in
`32.8 ms`. Roughly 97% of the source elapsed time is therefore compiler work;
further listener, event-loop, middleware, or VM-create micro-optimization
cannot close this cold-start gap.

The local full-stack launcher must not be used as a proxy for listener startup
without recording its polling behavior. Its former one-second health-check
sleep added up to one second after a successful process initialization before
React was even started. The launcher now uses a deadline-based 50 ms health
poll. In the `check-vjblog-fast-launcher` isolated-cache verification on
2026-08-29, a stable linked-artifact/compiler-service reuse reached backend
readiness in `0.423 s` and frontend readiness in `0.760 s`. Replacing a stale
compiler-service identity or recovering a deliberately terminated service
remained about two seconds: that is service-process recovery work, not an API
listener regression. The gate prints both timings on every run so this
distinction remains observable; it is a development-launcher measurement, not
a release latency claim.

The distributable unit cannot be bytecode alone. VJ has a compile-time semantic
contract that JavaScript does not: imported exported functions, structs,
interfaces, aliases, generic constraints/defaults, and dependency API identity
must be available before entry IR can be lowered. A valid installed pack must
contain a relocatable semantic-interface image, module bytecode, and explicit
dependency/initializer order. Its stable identity is the logical module name
plus content/toolchain/ABI inputs; the current canonical filesystem path is
used to locate and verify source, not as the pack key. This is the owning root
fix for cold source startup.

The first relocatable pack slice is now implemented. ReleaseFast installation
builds 55 per-module artifacts from `src/runtime/modulePackEntry.vj`; cache ABI
18 keys distributable modules by `std/<relative>` or `package/<relative>`
identity rather than the build machine's absolute path. Each manifest records
source, compiler, exported-API, dependency-API, and bytecode-content
fingerprints. `make check-vj-portable-module-cache` moves an unchanged package
and its cache between two synthetic installation roots, proves the package
artifact is reused, corrupts its bytecode and proves it is rebuilt, then changes
its source and proves invalidation again.

Ordinary cold `run` now seeds matching installed artifacts, compiles only the
application entry, links one self-contained artifact with initializer order,
and executes that artifact directly. It does not deserialize the same module
graph again as separate VM dependencies. On the same 29-module ReleaseFast
Express fixture, the observed cold trace reached `listener.ready` in `649.3 ms`
(`216.5 ms` semantics, `256.2 ms` pack materialization, `145.5 ms` relink); the
warm run loaded the linked entry in `6.0 ms` and reached the listener in
`14.1 ms`. This is a real reduction from the earlier `1,040.3 ms` source run,
but it is not Node-class cold startup. The remaining owning work is the
relocatable semantic-interface image, so installed dependencies do not enter
source parsing/semantic analysis, plus an aggregate/archive linker input that
does not reread every module to produce each application entry.

Cache identity is now semantic rather than timestamp-only. Cache ABI 18 checks
logical module identity and persisted source/API/compiler/bytecode fingerprints
for every dependency. A focused
gate mutates a source from `cache-v1` to same-size `cache-v2`, restores the exact
mtime, and proves that the old bytecode is rejected. The audit also found two
process-local startup-trace states: the CLI resolved trace symbols from the
native-link static archive while the network loader wrote to `libvj_core`.
Native-artifact tracing now has a separate implementation and C ABI; CLI/VM
tracing has one dynamic-core owner, so real `listener.ready` events are visible
again without state aliasing.

Startup evidence also needs isolation. The combined benchmark reported native
spawn-to-HTTP readiness between 374 and 958 ms while the internal listener
trace was 1.5 to 3.4 ms. A separate ten-process probe of the already-built
native fixture reached a real `/health` 200 in a 7.05 ms mean, versus a 51.51
ms Node mean on the same host. The combined harness currently runs runtimes in
a fixed order immediately after native compilation, so its startup number is
confounded by host state and cannot close M02 or M20. Startup comparison must
use isolated randomized rounds and report process spawn, listener registration,
and first HTTP success separately.

### Request-path diagnosis (2026-08-27)

The `Request`/`Response` compatibility path and the `RequestFrame`/
`ResponseSink` path must remain separate performance lanes. They share the
same libhv listener and response transport, so a material difference between
them is evidence about VJ execution and representation, not socket or HTTP
parsing speed.

After enabling the integrated owner callback and route plan in the ordinary
native benchmark lane, a c16/800 three-round run recorded these means:

| Lane | Mean req/s | What it proves |
|---|---:|---|
| Node Express | 22,140.0 | Reference Express/Node process on this host |
| VJ source Express | 4,397.7 | Cached VM framework execution |
| VJ native Express | 1,204.7 | AOT artifact using public `Request`/`Response` ABI |
| Node raw frame | 34,698.1 | Direct Node HTTP handler reference |
| VJ native frame/sink | 44,866.2 | Direct VJ transport/frame handler lane |

The ordinary native result is intentionally not presented as a win: it is
about 18.4x below the Node Express reference and is slower than the cached VJ
source lane. A c16/200 profile makes the boundary explicit. For 201 requests,
the public aggregate lane had 134 exact-route plan hits but spent an average
`0.512 ms` in dispatch and recorded 8,328 boxed values. The matching frame
lane had 201 plan hits, `0.002 ms` average dispatch, and 22 boxed values. The
reply averages were respectively `0.007 ms` and `0.009 ms`.

Therefore the listener, keep-alive writer, and basic response commit are not
the dominant remaining cost. The cost is the public aggregate ABI: lazy/dynamic
field reads, managed Request/Response ownership, generic JSON construction and
serialization, and calls through the general VJ stdlib surface. This is the
concrete VJ analogue of the V8 mechanisms in the reference set: Node's HTTP
work reaches a V8 hot function whose stable object shapes and call targets can
be optimized; VJ currently constructs and crosses generic managed boundaries
for every ordinary handler invocation.

The route-plan construction previously treated any earlier parameter route as
shadowing every later exact route. That excluded `POST /api/echo` merely because
an earlier `GET /api/items/:id` existed. The plan now checks whether the prior
pattern can claim the candidate method (including the `GET` -> `HEAD` rule).
Real-listener verification confirms `GET /health`, `GET /api/items/42`, and
`POST /api/echo` all return the expected 200 response; the two exact routes
enter the plan and the parameter route retains the full semantics path. This
is a routing-correctness repair, not an explanation away of the performance
gap.

The next implementation must compile eligible *ordinary* handlers into the
frame/sink entry ABI while preserving their source-level `Request`/`Response`
contract. Requiring applications to opt into a distinct raw-handler API would
only create a benchmark-only fast path and does not satisfy the product goal.

The 2026-08-27 c16 real HTTP fixture measured Node `10,103.0 req/s`, VJ
source `600.4 req/s`, and VJ native `864.1 req/s` after the first dispatch and
handle-cache slices. A subsequent route call-site slice measured Node `8,827.9
req/s`, VJ source `553.1 req/s`, and VJ native `877.0 req/s`. Both native
results remain in the same range and are not stable competitiveness wins; the
workload still shows the architectural gap described above. The current native
pipeline passes `272/272`, W15 reports `0 failed`, and the formatter lane is
intentionally independent and was not run.

### Benchmark coverage correction (2026-08-27)

The competitive Node/VJ HTTP harness currently exercises the legacy
`Request`/`Response` handler surface in `benchmarks/http/vjExpressBenchmarkServer.vj`:
`/health`, `/api/items/:id`, and `/api/echo`. It does not register the newer raw
`RequestFrame`/`ResponseSink` handlers used by the focused native-frame fixture.
Consequently, the current `vj-express-native` throughput result is evidence for
the dynamic-object path, not evidence that the frame/sink optimization is
effective. The frame path must receive its own like-for-like Node comparison,
and the legacy path must remain a separate regression baseline until the frame
path is complete and parity-verified.

This explains why the recent frame, fast-ABI, and exact-route work did not move
the main comparison by itself: the benchmark did not execute that code. No
competitiveness claim may combine the two workloads.

The first dedicated raw-frame comparison now executes the new code on both
runtimes. With 20 alternating GET/POST requests at concurrency 4, Node's raw
HTTP handler reached `8,492.9 req/s` with `58.1 ms` readiness, while VJ's native
frame/sink handler reached `808.5 req/s` with `447.6 ms` readiness. The route is
functionally correct and keep-alive reuse is proven, but the result disproves
the assumption that the frame ABI is already a fast path. It still pays VJ
string-return, handler-boundary, owner-scheduling, and response-commit costs.
The next frame slice must measure and remove those costs inside the frame/sink
execution path; route-index work alone is not a valid substitute.

After moving typed-request materialization out of the raw frame path, the same
lane at 100 alternating requests and concurrency 16 reached `16,181.2 req/s`
for Node and `9,218.9 req/s` for VJ native, with keep-alive reuse `85/85` and
clean native shutdown. The legacy dynamic-object lane in that run reached
`9,883.9 req/s` for Node and `3,392.8 req/s` for VJ native. This is a real
improvement in the targeted path, but it is still one controlled workload and
does not close the broader HTTP or startup competitiveness gates.

The next raw-frame slice removed the synchronous request-context `new/delete`
pair and the small-header `std::vector` allocation by using stack storage and
inline header slots for the synchronous direct handler. A fresh c16/100 run
measured Node `16,530.5 req/s` and VJ native `9,529.5 req/s` with `85/85`
keep-alive reuse and clean shutdown. The approximately 3.4% VJ improvement
from this change is useful evidence: per-request container allocation is not
the dominant remaining gap. A diagnostic run also showed that the legacy path
still creates thousands of boxed objects and releases over a thousand
request-scope roots in 100 requests. The next optimization must therefore
remove the VJ value/string and handler-boundary costs from the raw execution
model, rather than continue tuning request-container allocation.

Backend inspection found a second fixed-cost layer in the direct callback: it
was copying all libhv headers into an `unordered_map`, rebuilding a header-view
vector, and retaining the copied compatibility map even though the frame
handler already receives borrowed headers. The direct callback now borrows
libhv header storage, uses inline stack header views for the common case, and
does not populate the legacy `headers_by_conn` map; the legacy poll path keeps
its owned-copy contract. This is an execution-model correction, not yet a
competitiveness result. The post-change profile confirms that raw handler
dispatch remains approximately microsecond-scale, so the remaining end-to-end
gap must be measured in the libhv writer/event-loop and VJ transport boundary.

The next transport slice carried the synchronous backend owner through the
borrowed request ABI. Direct frame responses now use the request's live
`HttpResponseWriterPtr`/`HttpContextPtr` owner instead of looking up writer and
context objects by connection ID under the server mutex; typed and legacy
responses retain the map-based path. During validation, the first version
exposed an ownership-transfer bug: frame preparation clears the original
request after moving it into the frame context. The response owner was updated
to follow the moved request, and a real single-request listener check returned
the expected `GET /native ...` body. This closes a correctness issue and
removes a transport lookup from the direct path; it is not yet a stable Node
competitiveness claim.

### Native handler ABI v1 boundary (2026-08-27)

The two-argument HTTP fast path is now explicitly gated by
`VJ_NATIVE_HANDLER_ABI_V1`. A callable may enter the direct route only when
its generated dispatch metadata proves exactly two non-variadic aggregate
parameters and a void return. The result is cached per owner thread; closures,
native functions, malformed metadata, and other signatures use the checked
dispatch path. This turns the former implicit function-pointer assumption into
a versioned boundary without weakening the fallback contract. It is a safety
and correctness slice, not a throughput claim. The next performance slice must
still replace the dynamic Request/Response materialization and response commit
with typed frames.

### Pointer distinction for the real frame/sink ABI (2026-08-27)

The dispatch metadata previously encoded raw pointers and managed aggregate
handles as the same category. That made a two-word direct call look like a
fixed HTTP ABI even though it still received dynamic `Request`/`Response`
handles. Native code generation now emits a distinct pointer category, while
managed aggregates retain their existing category. Generic dispatch accepts
both representations, but the new `native_call_http_frame_handler_impl`
boundary accepts only the exact signature
`(VjHttpRequestFrame*, VjHttpResponseSink*) -> void`.

This is ABI groundwork, not Express integration or a performance claim. No
existing route is promoted to this boundary until the VJ surface can declare
the pointer handler type and the compiler can lower its request/response
operations without reconstructing dynamic objects. ReleaseFast build and the
native pipeline passed `273/273`; the formatter lane was not run.

The real native dynamic-object path now uses shape-versioned field metadata and
a four-entry monomorphic cache for repeated name lookups. Mutation advances the
shape version and invalidates prior entries. The first fresh c16 measurement
after this integration was Node `8,959.4 req/s`, VJ source `575.3 req/s`, and
VJ native `887.9 req/s`; it remains in the previous native range. This narrows
the diagnosis: field-name lookup is not the dominant request cost, so the next
implementation must address aggregate lifetime/ownership and execution
parallelism rather than add more lookup-cache entries.

The direct backend response slice is now wired end to end: the libhv callback
keeps a borrowed request context/writer in `VjPendingRequest::backend_opaque`,
and the native response sink commits through that owner directly, without the
server connection maps and mutex used by the compatibility path. A fresh
macOS arm64 c16/200 run measured Node raw HTTP at `25,536.8 req/s` and VJ
native frame/sink at `33,400.1 req/s`; both completed all requests with
keep-alive reuse `185/185` and graceful shutdown. The same run measured the
legacy Express-shaped lane at Node `12,569.3 req/s` versus VJ native
`465.3 req/s`. This is the decisive diagnosis: VJ's native transport/frame
engine can already exceed Node on the minimal like-for-like path, while the
remaining large gap is in the compatibility Express path—dynamic Request /
Response materialization, generic callable/VM boundary, and JSON/object
serialization—not in the socket loop alone. Future optimization must move
Express's common path onto the fixed frame/sink ABI and preserve the legacy
lane only as a correctness regression baseline.

The native pipeline also exposed and fixed a build-graph defect: the gate did
not depend on the installed `libnet_backend.a`, so generated native artifacts
could link against a stale archive after a backend ABI change. The gate now
depends on installation and macOS/Linux archive normalization explicitly.

The first request-scope ownership boundary now wraps native Express dispatch.
It records request-created dynamic aggregates and boxed JSON/arrays, then
reclaims only values that have not escaped through returned, stored, argument,
or async roots. VM execution uses a no-op implementation. The real c16 listener
run completed all 120 requests with keep-alive reuse `105` and graceful
shutdown; native measured `817.9 req/s` versus Node `9,627.6 req/s`. The
explicit cleanup cost means this is lifecycle evidence, not a performance win.
The next step is not another lookup cache or another ingress wrapper. The
native path does not stringify and then parse the event: it constructs a
`VjJsonValue` tree directly from the structured `VjPendingRequest`, wraps that
tree for VJ, and `createRequest` then materializes the public Request aggregate.
Two real fixed-frame experiments (including borrowed/transferred transport
strings) preserved correctness but regressed native c16 throughput to
`303-307 req/s`. This proves that changing ingress representation alone does
not remove the dominant cost; the request still crosses the aggregate value
boundary, generic handler ABI, and response serialization path. The mandatory
next hot-path change is therefore a coupled parameterized handler ABI plus
direct response writer. Only after that boundary is reduced should
request-created values move from tracking lists to a bump/region allocator,
retaining the same escape/promotion contract.

This ordering is a root-cause gate: a local cache change is not accepted as a
performance slice unless it removes an end-to-end allocation, representation
conversion, synchronization boundary, or dispatch tier visible in the real
HTTP workload. The current evidence shows that dynamic field lookup is not the
dominant cost; further field-cache expansion is therefore deferred.

### Rejected first implementation (2026-08-27)

A direct ingress experiment replaced the yyjson event with a legacy dynamic
object and boxed every event/header field. It preserved the three benchmark
responses and keep-alive reuse, but reduced native c16 throughput from the
previous `~1,214-1,240 req/s` ReleaseFast band to `~390-392 req/s` in the
Debug comparison. The result is a regression, not a successful optimization:
the dynamic object merely moved the conversion cost into repeated field-name,
allocation, and ownership ABI calls. The experiment was removed. The next
implementation must specialize handler invocation and response commit
together; another request-frame-only implementation is not justified by the
evidence.

A second fixed-frame prototype removed scalar event fields from the yyjson
tree and transferred transport string ownership into a frame wrapper. It kept
health, routed JSON, JSON-body, keep-alive, and graceful-shutdown behavior
correct, but two real c16 rounds measured only `303-307 req/s`. Moving the
string ownership reduced no meaningful cost because the hot path still creates
`Request`/`Response` aggregates, crosses the generic handler ABI, and performs
the same response work. This prototype was also removed. The next slice must
specialize the handler invocation and response writer together; ingress-only
representation changes are insufficient.

A third response-only experiment added `serverReplyJson`/`serverReplyJsonHead`
so JSON values could be serialized and committed through one native builtin.
The full VM/native ABI and Express path remained behaviorally correct, but the
real two-round c16 workload regressed native throughput to `313 req/s` from the
previous roughly `1,214-1,240 req/s` ReleaseFast band. The experiment was
removed. This shows that adding a larger builtin boundary without changing
the Request/Response ownership and execution model adds overhead rather than
removing it; response serialization must be redesigned as part of the same
parameterized handler ABI, not as an isolated convenience call.

A fourth probe constructed the complete typed `vj-express/request` object in
the native poll boundary. It preserved the health, routed JSON, JSON-body,
keep-alive, and graceful-shutdown contracts, but a controlled 100-request,
concurrency-8 run measured `1,044.9 req/s` with the probe enabled versus
`1,034.4 req/s` with it disabled. The difference is not stable, and the
enabled process also allocated more resident memory. This falsifies the
hypothesis that moving Request construction into C++ is sufficient. The
probe remains opt-in only (`VJ_NATIVE_TYPED_REQUEST=1`); production work must
implement a lazy, owner-local frame with borrowed transport slices and
promotion only when user code asks for query, cookies, body, or other
aggregate fields.

### End-to-end profile evidence (2026-08-27)

The native runtime now has an opt-in `VJ_HTTP_PROFILE=1` probe. It records
`poll -> event ready`, `event ready -> reply entry`, and native reply time, then
prints one aggregate at server shutdown; the default path has no timing or
logging work. On the real 400-request/c16 harness using the current Debug
artifact, the no-profile baseline was `321.7 req/s` and the profile run was
`321.7 req/s`, so the aggregate probe did not materially perturb throughput.
The profile run reported `dispatch_avg_ms=2.785` and `reply_avg_ms=0.012` over
401 requests (including readiness). This is boundary evidence, not a final
performance claim: the dispatch interval still contains the complete VJ
Request/Response materialization, routing, handler, and JSON serialization
path. It confirms that the response transport is not the dominant cost and
keeps the next implementation focused on the request/handler ABI.

### Why local optimizations plateaued (2026-08-27)

The experiments establish a cost-model mismatch. The successful changes so
far remove individual checks, lookups, or variadic dispatch overhead, but the
request still crosses all of these boundaries on every message:

`event construction -> Request materialization -> Response materialization ->
generic VJ handler call -> JSON value construction -> response serialization`.

Node's relevant advantage is a whole execution pipeline: libuv keeps I/O
ownership and readiness separate from user work, while V8's shapes, inline
caches, tagged values, and tiered code generation reduce the cost of repeated
object access and calls. A cache at one boundary cannot compensate for the
allocations and representation changes at the other boundaries.

### Cross-module inlining audit (2026-08-27)

The ordinary native application compile intentionally emits stdlib imports as
external references and links the prebuilt `libvj_stdlib_native.o` only after
LLVM has optimized the application unit. LLVM's `default<O3>` pipeline is
therefore present but cannot inline the VJ Express response chain across that
object boundary. VJ's own IR inliner has heuristic and cloning scaffolding,
but its three pass entrypoints are unimplemented stubs returning `false`.

This explains why route-plan, frame, callable-cache, and field-cache work can
improve one boundary yet leave the managed Express path far behind: the small
cross-module wrappers that V8 normally sees as one hot region remain separate
native calls in VJ. The first source-compatible ordinary-handler lowering must
include a guarded cross-module inline region (or target-matched bitcode LTO),
with a generic external-call fallback for reflection, async, unknown calls,
and escaping values. A route adapter that retains external `sendJson`, JSON,
and reply calls is not the V8-equivalent optimization tier.

### Initial target-matched bitcode LTO proof (2026-08-27)

The release runtime build now emits `libvj_stdlib_native.bc` in addition to
the normal object bundle. An explicit `VJ_NATIVE_STDLIB_LTO=1` release native
executable compiles its application module to bitcode and asks the linker for
full LTO; the normal object bundle remains the default/fallback path. During
the first real link, `ld64.lld` correctly rejected the VJ bitcode because the
module had no data layout. The LLVM emission path now records the target
machine's layout before serializing bitcode. The benchmark Express fixture
then linked and served its expected `/health` response through the LTO path.
This establishes a correct cross-module optimization transport, not yet proof
that the optimizer eliminated the dynamic response chain or improved RPS.

### L5 accounting separation measurement (2026-08-27)

The initial LTO comparison made a second compiler-wide cost visible: every
native IR instruction called the L5 exact-accounting function. That mechanism
is correct for an isolated capability worker with a hard instruction limit,
but it is the wrong default for a long-lived HTTP server. Native compile options
now distinguish this worker-only mode; the ordinary AOT path omits the calls,
while the worker retains its dynamically consumed wire ABI symbols explicitly.
The L5 suite remains green (19/19). The c16/800 three-round native Express
mean improved only from 1192.3 to 1219.8 RPS. Therefore tick placement was a
real architectural mistake but not a plausible explanation for the remaining
order-of-magnitude gap; managed aggregate representation and generic call/root
ownership remain the selected next boundary.

### Ownership experiment result — 2026-08-27

The boxed-object local-first implementation now keeps request-created arrays
and JSON wrappers out of the process registry until they cross a persistent
root boundary. C++20 runtime tests passed `3295/3295`; native pipeline tests
passed `273/273`. On a fresh ReleaseFast real-listener workload (400 requests,
concurrency 16), Node measured `14,678.0-16,441.1 req/s` and VJ native
`5,301.5-5,410.8 req/s`, versus the preceding VJ native band of
`3,650.5-3,772.5 req/s`.

This validates the ownership diagnosis but also falsifies the narrower claim
that the registry is the dominant bottleneck. The next implementation must
remove the managed Request/Response aggregate graph from the hot route entry,
introduce a fixed parameterized handler ABI and direct response sink, and only
then add isolated per-worker runtime contexts. Shared-runtime threads remain
rejected because real concurrent load produced `socket hang up`; Node's
multi-owner model requires independent heaps and explicit message transfer.

### Process-boundary audit — 2026-08-27

The current `std.process` surface is argv-only: it can spawn, wait for,
terminate, kill, and close a child, but it does not provide an IPC channel,
handle transfer, worker lifecycle events, or a supervisor-owned listener.
Therefore it cannot yet implement Node cluster semantics. Starting several VJ
processes independently would not share the listener or define request/result
ownership and would be an invalid substitute for cluster. The process-worker
batch must first add an owned IPC/transfer record and supervisor lifecycle
contract, then connect those records to independent VJ runtime contexts.

### ProcessChannel implementation checkpoint — 2026-08-27

The native process layer now contains a POSIX `ProcessChannel` foundation:
`socketpair` connects child stdin/stdout, the parent channel is non-blocking,
the raw receive path supports a bounded read and timeout, and close reclaims
the descriptor with the process record. `zig build` passes.
This is deliberately not counted as cluster completion: the channel is not
yet exposed through a VJ contract, has no VM parity, listener-handle transfer,
or supervisor lifecycle tests. Those are required before a worker can receive
VJ-owned requests.

### ProcessChannel framed protocol checkpoint — 2026-08-27

The native channel now also has a bounded framed-message layer for the future
worker supervisor. `sendFrame` and `receiveFrame` use a four-byte big-endian
length prefix, reject frames larger than 1 MiB, handle partial non-blocking
I/O, share one deadline across header and payload reads, and fail closed on
timeout or EOF. `zig build`, `zig build test-cpp20-runtime`, and
`zig build test-native-pipeline --summary line` pass (`3189/3189` C++20 runtime
checks and `273/273` native pipeline checks). This proves compilation and
existing runtime compatibility only. The independent
`zig build test-native-process-channel` gate now also passes against the
production native-link archive, exercising a real `/bin/cat` child,
bidirectional frame round-trip, descriptor reclamation, and the 1 MiB limit.
The shared channel substrate is also included in the VM stdlib build path;
`zig build test-cpp20-vm` passes (`181/181`) after closing the disabled-native-tier
polling branch. A VM-facing channel contract and supervisor lifecycle test are
still open.

The short post-guard benchmark confirms the diagnosis. With the same
100-request, concurrency-16 workload, Node reached `7,408.9 req/s`, VJ source
reached `520.5 req/s`, and the VJ native executable reached `941.3 req/s`.
Native startup was `527.97 ms` versus Node's `111.74 ms`; native p95 was
`24.54 ms` versus Node's `8.13 ms`. The shape-guard correction preserved all
273 native pipeline tests, but did not change the order of magnitude because
the request still pays materialization, generic handler dispatch, single-owner
scheduling, and lifetime costs. This is evidence against another isolated
field-access optimization and in favor of a combined RequestFrame/handler ABI
slice.

### Lazy RequestFrame checkpoint (2026-08-27)

The previously withdrawn lazy-request probe now has an explicit object-lifetime
ABI: a dynamic object may own a field loader, a destroy callback, and a loaded
bitmap; the loader materializes a field on first indexed or named access, and
the destroy callback releases the transferred `VjPendingRequest`. A real
100-request/c16 run with `VJ_NATIVE_LAZY_REQUEST=1` completed all requests,
reused 85 keep-alive sockets, and exited gracefully. In the same Debug
artifact family, the native sample was `973.5 req/s` at `22.84 ms` p95,
compared with `941.3 req/s` at `24.54 ms` p95 without the lazy probe. This is a
promising single-round result, not a stable performance claim; the feature
remains opt-in until repeated rounds and ownership stress tests establish
bounded memory and no semantic regressions.

The follow-up 400-request/c16 stress changed the interpretation: two lazy
rounds measured `367.6` and `368.1 req/s`, while a profiled comparison measured
`371.0 req/s` with lazy enabled and `366.3 req/s` without it. Both paths showed
385 keep-alive reuses, graceful shutdown, and the same `~2.2 ms` average
dispatch interval. The earlier 100-request improvement was therefore not
reproducible. Lazy RequestFrame remains a valid lifetime mechanism and an
opt-in experiment, but it is not yet a throughput win; the dominant cost is
the owner-thread dispatch graph after ingress.

The ownership probe also exposed a lifecycle defect: the `serverPollValue`
aggregate is returned before `dispatchRequestCore` begins its request scope.
Therefore, the current scope cleanup cannot prove that the poll event is
reclaimed. A temporary explicit-release API was tested, failed to establish a
stable ownership contract, and was removed after a shutdown regression. The
next implementation must make returned aggregate ownership explicit in the
native return ABI itself, then couple that ABI to a parameterized handler
entry and response commit. No throughput claim is valid until the ownership
counter remains bounded and shutdown remains graceful.

### Request-scope boundary correction (2026-08-27)

The request scope was moved from `dispatchRequestCore` to the public request
owners `pollServer` and `dispatchRequest`. This places `serverPollValue`
ingress inside the same native lifetime region as Request/Response creation
and handler execution. A real 20-request/c4 run remained correct and shut down
gracefully; the profile reported `returned_roots_last=67` and
`stored_last=117`. A 100-request/c16 run also shut down gracefully, but still
reported `returned_roots_last=171` and `stored_last=273`. The remaining
failure was then isolated to raw/tagged ABI matching rather than a missing
scope call. Scope cleanup now canonicalizes the legal VJ raw, object, array,
and integer representations before removing a transient returned root. A
100-request/c16 run completed with graceful shutdown, `scope_ends=100`,
`scope_released=1099`, `returned_roots_max=41`, `returned_roots_last=38`, and
`stored_max=143`. This closes the demonstrated request-lifetime growth for
the workload; arena allocation remains a separate optimization and still
requires escape/promotion verification.

### Process-start initializer evidence (2026-08-27)

`DYLD_PRINT_INITIALIZERS=1` on the generated HTTP native executable showed 30
application-level initializers before the generated entry reached
`native.listener.ready`. The HTTP artifact no longer links GUI or audio
frameworks after capability closure, so this startup debt is not explained by
those optional libraries. The remaining candidates are process-wide C++
runtime/static initialization and generated module initialization. This is a
separate startup workstream from request throughput: the next startup slice
must identify and measure each initializer before moving state to lazy owner
local storage. A broad global-state rewrite without that evidence is not
accepted.

The generated native bundle currently folds 54 dependency modules and the
bundle anchor deliberately references a broad standard-library surface. This
is closer to a static module image than to Node's demand-driven startup
snapshot: it improves reuse of compiled code, but it also makes module
initialization part of every process start. The next design must emit a
capability-specific startup image from the application's resolved import graph,
while retaining the current native archive as a link-time symbol provider.

### Single-image release checkpoint (2026-08-30)

The release graph now passes `-Dsingle_file_native=true` explicitly. In that
mode `vj_application_runtime` is produced as a static archive and embedded in
`vj-server`; the resulting macOS ARM64 server has no dependency on
`@rpath/libvj_application_runtime.dylib`. The cross-target macOS SDK/framework
failure was fixed at the producer: the runtime itself now receives the SDK
framework search paths. This removes one dynamic-image boundary, but it is not
an application startup snapshot: VM/GC/stdlib/module initialization still
occurs after process launch.

### Embedded network backend checkpoint (2026-08-30)

The ReleaseFast single-file server now embeds the network backend archive in
the application runtime and retains the dynamic backend loader only for
development and plugin hosts. The embedded configuration keeps a direct ABI
reference, so the linker cannot discard the provider merely because the
runtime ABI is discovered by name. A real linked VJBlog listener reached
`/health` 200 in approximately `0.73 s`; artifact, VM, and module loading
together took approximately `21 ms`, and the trace contained no network
backend `dlopen` phase. This is a Node-style built-in backend boundary, but it
does not close the versioned relocatable startup-image contract or Node parity.

The subsequent current-artifact probe measured the server's pre-main interval
at `0.665 ms`, schema validation at approximately `1 ms`, and App plus route
construction at approximately `1–2 ms`; five real listener rounds stayed in
the `18.5–21.6 ms` internal range. This separates the earlier outer-process
polling variance from VM and application initialization. The remaining
startup-image work is therefore specifically about cross-process restore and
pre-main/process-image parity, not another generic module-load optimization.

### Lazy module-function materialization checkpoint (2026-08-30)

The linked-bytecode VM no longer creates a managed `VjFunction`, canonical
closure, name string, and global cell for every function in every loaded
module. Exported functions, qualified cross-module bindings, and explicit
module initializers remain available during load; unqualified private helpers
are materialized on their first direct call or closure creation. The lazy
path is owned by the module cache and is also used by direct interpreter and
mid-tier calls, so it does not add a compatibility lookup layer. The first
implementation exposed a real split-image regression for a qualified private
helper and was corrected by treating qualified names as part of the executable
module interface. `zig build -Doptimize=Debug`, the module suite (60/60), the
Express application smoke, and `make check-vj-server-linked-vjblog` passed
after the correction. This reduces eager managed-object construction but does
not serialize VM state; a startup snapshot remains open.

### Dependency tiering checkpoint (2026-08-27)

When the VM native tier is enabled, cached dependency bytecode is now rebuilt
with retained IR for the current process and its canonical source identity is
restored at graph load. This closes the former `missing_retained_ir` boundary:
the `std/json` dependency reached promotion setup in a real workload. Promotion
then failed at the next honest boundary because the JIT creates one execution
module per VJ module, while the dependency function still references a
cross-module VJ call graph. The next implementation must link a retained module
graph (or emit stable cross-module entry stubs) before dependency promotion can
be considered complete. The current path is intentionally measurable and is
not yet a startup-performance win because it recompiles dependencies.

The follow-up probe found two additional ABI boundaries. First, direct core
collection builtins such as `_array_new` and `_array_len` were not represented
in the minimal declaration contract; a core contract table now covers the
native array/string-handle surface, and exception edges now receive explicit
minimal declarations. Second, an LLVM function address is not proof that its
external VJ calls are resolved. The JIT now rejects unresolved non-runtime
function declarations before returning a native entry, preventing a promotion
from turning into a process crash. The retained module graph is now assembled
before background compilation, but managed-value promotion remains closed by
the scalar-only gate below until VM values and native runtime values share a
versioned ownership ABI.

### Native runtime resolver checkpoint (2026-08-27)

The native JIT now exposes a host-owned `NativeJITSymbolResolver` callback in
its ABI. Resolution first consults the embedder callback and then the platform
dynamic symbol table. This preserves the backend/core layering while allowing
static or hidden-linkage executables to provide runtime addresses explicitly;
the JIT no longer needs to depend on the VJ runtime implementation to resolve
them. The API is present and `zig build` passes, but the default VJ executable
has not yet wired a complete runtime symbol registry. JSON/Express native
promotion therefore remains open until the host resolver covers the complete
referenced ABI and the retained VJ module graph is linked as one closure. The
CLI now links the `vj_native_link` provider and injects its resolver into the
VM, so the static/hidden-linkage runtime-symbol boundary is closed for the
current host. The real JSON promotion workload then progressed past
`vj_native_throw_typed` resolution and now fails only on cross-module VJ calls
such as `std/json.vj -> std/array.vj::len`; retained module graph linking is
the remaining closure task.

## Primary references

- libuv design: https://docs.libuv.org/en/v1.x/design.html
- libuv worker pool: https://docs.libuv.org/en/latest/threadpool.html
- Node event-loop guidance: https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop
- Node worker threads: https://nodejs.org/api/worker_threads.html
- Node task queues: https://nodejs.org/api/process.html
- V8 hidden classes: https://v8.dev/docs/hidden-classes
- V8 fast properties and inline caches: https://v8.dev/blog/fast-properties
- V8 Maglev tier: https://v8.dev/blog/maglev
- V8 pointer compression and tagged values: https://v8.dev/blog/pointer-compression

### Owner-local frame contract checkpoint (2026-08-27)

The first R1 contract is now present in
`include/vj/runtime/vj_http_execution_frame.hpp`. `VjHttpRequestFrame` is
move-only and exposes borrowed method/URI/query/body slices plus an explicit
release callback. `VjHttpResponseSink` has an atomic terminal state, so commit
and cancel are mutually exclusive and each can be accepted at most once.

`zig build test-cpp20-runtime` passed `3205/3205`, including move/release and
commit/cancel tests. This is an ownership and state-machine proof only. The
existing `VjPendingRequest` transport ABI and Express dynamic Request/Response
path are intentionally not switched yet; the next slice must perform one
well-defined transfer into this frame and prove abort, timeout, keep-alive,
and shutdown ownership before any throughput comparison is meaningful.

### Authenticated static response sidecar checkpoint — 2026-08-29

The native static-text sidecar now separates source-shape validation from IR
representation details. It requires an exact synchronous two-parameter VJ
handler containing one `sendText(response, literal)` source call, then requires
exactly one IR call carrying the authenticated terminal-response effect. The
effect is granted only to the installed `express/response.vj` export after
canonical standard-library path resolution; a project-local same-name function
cannot acquire it.

This matters because the IR may remove an unused request parameter or materialize
the discarded boolean result as temporary storage. Those non-observable IR
differences previously caused a valid `let _ = sendText(...)` handler to miss
the sidecar and fall back to aggregate Request/Response construction. The real
native listener gate now verifies that `/automatic-get` enters the frame/sink
route plan while unsupported handlers remain on their checked fallback.

### Fixed header-view checkpoint (2026-08-27)

The owner-local frame now carries a fixed borrowed header view alongside its
method, URI, query, and body slices. The native lazy loader builds that view
from the transferred request record and reads header/cookie values through the
frame rather than reaching back into the transport record. Move semantics
preserve the header view and clear it on the moved-from frame; the C++20
runtime gate passes `3531/3531` and the native pipeline passes `273/273`.
This closes a missing ABI field, not the full RequestFrame task: response
commit is still routed through the legacy server/connection lookup and the
Express handler still receives the dynamic Request/Response graph.

The first opt-in listener comparison after wiring the frame into the existing
lazy RequestFrame path used the same Debug artifact and 100 requests at
concurrency 16. The frame-enabled native path completed `100/100` with
keep-alive reuse `85` and graceful shutdown, but measured `517.9 req/s` and
`71.18 ms` p95. The adjacent no-lazy path completed the same workload with
`913.9 req/s` and `23.53 ms` p95. This initially appeared to be a regression,
but it is not a performance claim: the frame contract is now exercised and the
lazy path remains opt-in until repeated profiling separates loader cost from
scheduling noise.

A controlled profiled rerun then separated the phases. With the same 100/c16
workload, lazy dispatch averaged `0.852 ms` and no-lazy dispatch averaged
`0.864 ms`; both reply phases were about `0.015 ms`, and both completed
gracefully. The unprofiled throughput samples (`517.9` and `913.9 req/s`) are
therefore treated as scheduling noise rather than proof of a lazy regression.
The stable conclusion remains that lazy materialization is not a measurable
throughput win; the dominant work is still the managed request/handler graph.

### Lazy-object audit checkpoint (2026-08-27)

The source audit explains why the lazy probe is not the V8 equivalent of a
frame. `native_http_lazy_typed_request` still creates a 19-field typed dynamic
object and registers every public field name. A first access then enters the
universal object getter, invokes the loader, records dynamic ownership, and
returns a managed value. It avoids eager parsing, but it does not avoid the
dynamic-object ABI or managed-value boundary.

The no-lazy structured path consumes the transport record through a JSON node
with its own representation and does not perform that 19-field typed-object
setup. The next fast path must therefore have compiler-visible fixed slots and
direct frame accessors; it must not add more flags, field-name caches, or lazy
callbacks to the universal dynamic object. This is an implementation
constraint derived from source and profile evidence, not a throughput claim.

### Native-tier closure lowering checkpoint (2026-08-27)

The VM native tier previously sent retained IR directly to LLVM while the AOT
path first ran `native_closure_bind_lower`. That made an unrelated captured
closure leave `IR_LOAD_CAPTURE` in the module and reject promotion of otherwise
eligible hot functions. The VM path now invokes the same compiler-owned lowering
when the product build includes it; focused runtime targets without compiler
passes explicitly remain closure-free native-tier targets. The closure pack
provider and its pointer/i64 ABI contract are also registered in the native
runtime resolver.

Evidence: `zig build` passed and the C++20 runtime wrapper suite passed
`3472/3472` after the asynchronous promotion contract was introduced. A
manually built native Express executable served both `/health` and
`POST /api/echo` correctly with the native-tier environment enabled. The
source/native HTTP fixture completed 100 requests at concurrency 8 with the
native-tier environment enabled; the earlier `socket hang up` was eliminated.

The owner-turn batching slice then processed up to 16 ready requests before
returning to the outer framework loop, while retaining one request scope and
one response completion per request. The real 100-request/concurrency-16
follow-up measured VJ native `976.3 req/s` before batching and `993.5 req/s`
after batching. That change is within single-round variance and is retained as
the correct scheduling shape, but it is not counted as a material throughput
win. The dominant request/handler and managed-value boundaries remain open.

### Native-tier owner and managed-ABI checkpoint (2026-08-27)

Promotion no longer invokes LLVM synchronously from the VM/event-loop owner.
The owner prepares closure lowering, snapshots the retained module graph, and
queues one compilation job. The worker owns the temporary JIT; the owner polls
completion and installs the entry only after an acquire/release handoff. VM
destruction joins the worker before releasing JIT code. This follows libuv's
owner-thread rule and V8's separation between execution and compilation work.

The first real listener probe then exposed the next correctness boundary:
`stdlib/std/string.vj::substring` passed a VM `VjString*` to the native
executable ABI's `VjNativeString*`, whose layouts and allocation ownership are
different. The VM tier therefore accepts only scalar, call-free IR functions
until a versioned managed `VjValue`-bit ABI performs explicit GC-root and
string/object ownership transitions. This is an intentional safety gate, not
a performance claim; the next implementation task is that managed ABI, after
which route-handler promotion can be attempted again.

The native pipeline also exposed and fixed an independent closure-lowering
defect during this work. The owned-closure expansion was constructing an
`IR_CLOSURE` environment and passing that environment as the function entry
point to `vj_closure_pack_owned`; the generated executable consequently jumped
to the environment address. The expansion now emits `IR_LOAD_FUNC` for the raw
entry point and keeps environment construction in the owned pack itself.
`zig build test-native-pipeline --summary line` now passes `273/273`, including
the struct function-field transport contract. This closes a correctness defect
in the native path; it does not yet establish Express handler promotion or
Node-level throughput.

The typed field-read ABI exists as a runtime primitive that checks the expected
aggregate type id and returns the stored value through an indexed path;
mismatches and invalid handles return the existing safe zero result. Compiler
emission of that primitive was withdrawn from the general `IR_STRUCT_GET` path
after the polymorphic generic/interface regression below. It is not yet a
valid V8-style shape guard because VJ's static aggregate type may differ from
the concrete implementation carried through `any`.

### Request materialization re-audit (2026-08-27)

The first typed-Request experiment does not yet implement the Node/V8-style
borrowed request frame. `native_http_typed_request` eagerly allocates all 19
Request fields, query/cookie/header objects, route objects, and body values on
every request. It therefore changes the representation without removing the
allocation and managed-value work that dominates the dispatch interval. The
framework also previously called `createRequest` and then discarded its result
when a typed frame was present; that duplicate materialization is now removed.

The controlled 100-request/concurrency-16 listener run with the typed probe
enabled measured VJ native `983.8 req/s` versus `950.7 req/s` in the adjacent
disabled run; the difference is single-round variance and is not a performance
claim. The result confirms the root cause: the next implementation must use a
borrowed/lazy RequestFrame with explicit field accessors and a versioned managed
handler ABI. It must not merely construct the same aggregate earlier in C++.

### Request-frame guard correction (2026-08-27)

The attempted lazy RequestFrame injection was withdrawn after the full native
pipeline exposed that a generic/interface aggregate path was being treated as
an exact nominal shape. That is a semantic error: a value recovered through
`any` may carry a concrete implementation type different from its static
interface or generic view. The complete `test-native-pipeline` suite is back to
`273/273` after removing the unsafe runtime injection and disabling the
over-aggressive typed field fast path for polymorphic values.

The design requirement remains unchanged, but it is not yet implemented: the
next RequestFrame must carry an explicit representation/shape identity and a
managed ownership contract. A borrowed/lazy frame cannot be added by merely
attaching a callback to the existing universal dynamic object; it needs a
separate frame storage contract plus correct interface/generic traversal.

### Concurrency scaling evidence — 2026-08-27

The same ReleaseFast listener fixture was run at concurrency 1, 16, and 64.
VJ native measured `3,563-4,433 req/s` at c1, `5,301-5,411 req/s` at c16,
and `5,224-5,408 req/s` at c64. Node measured `6,092-6,500`,
`14,678-16,441`, and `15,259-16,194 req/s` respectively. VJ gains some
batching benefit but reaches a flat ceiling after c16; this is direct evidence
that the current owner loop is the scaling limit. The implementation priority
is now per-worker runtime ownership and explicit request distribution, not
further single-owner micro-optimization.

### Current phase attribution checkpoint — 2026-08-27

A fresh ReleaseFast c16 run (400 requests, one round) measured Node at
`15,731.9 req/s` and VJ native at `5,182.4 req/s`, with keep-alive reuse
`385/400` on both listeners. VJ native client p50 latency was `2.92 ms`,
versus Node `0.67 ms`. With `VJ_HTTP_PROFILE=1` on a 120-request c16 run,
the VJ native owner reported average ingress `0.139 ms`, dispatch `0.175 ms`,
and response commit `0.011 ms`; the client still observed p50 `3.13 ms`.
This separates the measured framework execution interval from queueing and
transport scheduling visible to the client. The result reinforces that the
next slice must change ownership and distribution boundaries, not add another
single-owner field cache. The benchmark is comparative evidence, not a claim
that either implementation is universally faster.

### Integrated native owner-loop checkpoint — 2026-08-27

The native libhv backend now has an explicit `VJ_NATIVE_INTEGRATED=1` mode.
It registers a checked request callback before dispatch, transfers the owned
`VjPendingRequest` directly to one native VJ owner on the libhv callback thread,
and completes the existing response ownership path without the
`PendingReq` mutex/CV dequeue. VM execution uses the separate VM-owner reactor
documented below; only compatibility polling remains on the queued path. The first real mixed 120-request/c16 run passed all response-body
assertions and keep-alive reuse `105/120`, exited naturally, and measured VJ
integrated `4,648.0 req/s` versus Node `9,648.1 req/s`. This is an owner-boundary
correctness checkpoint only: the callback still constructs the structured event
and does not yet provide the fixed RequestFrame/ResponseSink ABI or isolated
multi-worker heaps, so the mode remains opt-in.

### Linked-VM owner-reactor checkpoint — 2026-08-29

The VM implementation of `std.net.runNativeWorkers` no longer returns false
and leaves `stdlib/express/appServer.vj::run` to execute its interpreted
`while`/poll loop. It now blocks on the backend wakeup path, dequeues a bounded
batch, invokes the framework closure through `vj_vm_call_value` on the same
VM owner thread, and runs ready task plus microtask checkpoints between IO
callbacks. libhv callback threads still only enqueue transport records; they
never enter a VM closure.

`make check-vj-server-linked-vjblog` proves this path with a linked VJBlog
artifact, a real listener, two `/health` requests, shutdown, and the startup
trace event `reactor.vm_owner`. The observed warm Debug linked-server run
reached `listener.ready` at `62.692 ms`, with first and second health requests
at `44.851 ms` and `19.273 ms`. This is an ownership and event-loop-boundary
correction, not a Node-throughput claim: transport copies, managed JSON event
construction, dynamic Express dispatch, and single-VM scheduling remain
separate measured optimization work.

### Fixed-frame callback experiment — 2026-08-27

The integrated callback was temporarily switched to the existing lazy
`VjHttpRequestFrame` constructor and a real c16 mixed benchmark was started.
The run did not complete within the benchmark timeout and left the native
server alive until the harness was interrupted. The change was reverted; no
throughput or correctness credit is assigned. This is direct evidence that the
frame ABI is not yet closed for callback delivery: frame destruction,
request-body ownership, handler return roots, and response completion still
need one explicit end-to-end contract before the fixed frame can replace the
structured event.

### Callback body ownership checkpoint — 2026-08-27

Callback-owned request bodies now stay in the structured event itself; only the
queued/staged compatibility path uses the process-global poll-body table. This
removes one mutex/map round trip from the integrated listener without changing
the VM/native staged-body contract. Two real ReleaseFast c16 rounds measured
native integrated `5,260.2` and `5,247.7 req/s`, within the prior
`5,301-5,411 req/s` range. No stable throughput credit is assigned. The
negative result narrows the dominant gap to generic dispatch, dynamic value
allocation, and shared owner-runtime scheduling rather than the body table.

### Request-local string ownership checkpoint — 2026-08-27

Native boxed strings are now registered in the active request-local registry,
and string values are recognized as valid escape candidates for promotion. A
dedicated runtime regression test was added to prove temporary strings are
destroyed at request-scope end rather than entering the process-global boxed
registry. The native pipeline remains green at `273/273`, and real HTTP body
assertions remain green. The dedicated `test-native-runtime-strings` target
could not link in this dirty worktree because its pre-existing async/promise
 symbols are missing from the test link set; no dedicated runtime-string execution
credit is assigned until that link gate is repaired.

### Lazy-frame A/B result — 2026-08-27

The same ReleaseFast c16 workload was repeated with
`VJ_NATIVE_LAZY_REQUEST=1`. Node measured `15,315.4 req/s` and VJ native
`5,013.1 req/s`, compared with `15,731.9 req/s` and `5,182.4 req/s` without
the flag. The one-round difference is not a stable regression claim, but it
also provides no throughput gain. The lazy frame currently still feeds the
generic VJ request/response graph and dynamic route execution; changing the
ingress representation alone is therefore not equivalent to V8's optimized
object and call pipeline. Keep the feature opt-in until a fixed handler ABI,
direct response sink, and repeated multi-round evidence are complete.

### Two-event-loop boundary audit — 2026-08-27

The current libhv backend sets `HttpServer::setThreadNum(1)` and defers every
request from the libhv callback into a `std::queue<PendingReq>`. The callback
copies the URI, query, body staging, and all headers; the VJ owner later waits
on the mutex/condition-variable queue and calls `serverPoll*` to dequeue the
record. This creates a second event-loop boundary that Node's normal HTTP path
does not have: readiness and request callback execution are separated by a
cross-thread queue before the VJ handler even starts. Increasing libhv's thread
count would not fix this because the VJ application and response writer remain
single-owner objects. The next transport slice must provide an integrated
owner-loop mode in which one isolated VJ runtime owns readiness, request frame,
handler execution, and response commit; the queued mode remains the checked
fallback for VM and compatibility paths.

### Polymorphic handler feedback checkpoint — 2026-08-27

The native direct two-aggregate handler path now uses an eight-entry
thread-local polymorphic inline cache for previously validated callable ABI
signatures. Cache misses retain the existing symbol lookup, signature
validation, and checked-dispatch fallback; closures, native functions, and
invalid values are not admitted by the fast path. Native pipeline verification
passed `273/273` and C++20 runtime verification passed `3445/3445`. This is a
bounded V8-style call-feedback slice, not evidence of end-to-end throughput
parity; fixed Request/Response ownership and isolated worker runtimes remain
the dominant open architecture items.

### Fixed-frame protocol closure checkpoint — 2026-08-27

Fixed frame delivery first failed because public type lookup compared the
`vj-express/request` import alias with the artifact's physical owner path.
After correcting public-export authorization, the lazy loader was found to
write into the empty dynamic storage vector instead of the inline 19-slot frame
storage. Finally, the JSON-facing protocol was corrected to recognize native
dynamic object handles in `nodeType` and `objectHas`. A ReleaseFast native
listener now passes real `GET /health`, `GET /api/items/42`, and `POST
/api/echo` body checks. The first 120-request/c16 run completed all requests
but measured only `1,078.5 req/s` and required forced shutdown, so this is a
correctness/ABI checkpoint, not a performance credit. The frame still enters
the generic Express dispatch graph and is not yet the Node/V8 specialized
handler equivalent.

### Exact-route direct-node checkpoint — 2026-08-27

The router now takes an exact `method/path` match directly and reserves the
general matcher for parameter, wildcard, regex, and mounted patterns. This
mirrors the first node in a compiled route plan without changing matching
semantics. A single real ReleaseFast c16 mixed run measured native `3,145.5
req/s` with all `120/120` body assertions and graceful shutdown. Because this
is inside the established variance band and was not a repeated A/B experiment,
no throughput credit is assigned; the next route slice must replace the linear
route scan and generic handler entry rather than add more conditionals.

### Route-index audit correction — 2026-08-27

The existing `stdlib/express/radixRouter.vj` is not an indexed radix execution
plan. It stores routes in a JSON `routes` array, scans every candidate in
`radixSearch`, allocates a result object, and is not used by the maintained
`matchRouteInfo` dispatch path. The maintained Express path still scans
`routeRecords` linearly. The exact-route comparison above is therefore only a
direct-node fast path, not a radix-tree or compiled-route implementation. The
real next task is an immutable method/path index that retains route precedence,
middleware metadata, parameter extraction, and direct handler identity.

### Immutable exact-route index checkpoint — 2026-08-27

`Router` now derives an immutable exact-route index and the first pattern-route
boundary whenever the value is rebuilt during registration or mounting. The
main matcher may use the index only when no earlier parameter, wildcard, or
regex route can claim the request; otherwise it preserves registration order.
A real ReleaseFast c16 mixed run completed `120/120` requests with graceful
shutdown at `2,989.0 req/s`, so no throughput credit is assigned. In the
benchmark, `/api/items/:id` precedes `/api/echo`, correctly disabling the
post-pattern exact shortcut. A full method/path trie or hash index and fixed
handler entry remain open.

### Explicit VM ownership bridge checkpoint — 2026-08-27

The integrated native HTTP callback now carries the originating `VjVM*` in
its callback context and enters/leaves that VM explicitly on the libhv callback
thread. The native-link archive also owns the small VM-context TLS bridge, so
native artifacts do not depend on compiler/VM executable linkage. This closes
the previously implicit thread-to-VM association, but it does not create
isolated workers: native roots, promise/task state, response maps, and the
handler value graph are still process/shared or server-owned. ReleaseFast
build and the full native pipeline passed `273/273`; no throughput credit is
assigned. The next task remains a real per-worker runtime context with explicit
lifetime and transport ownership.

The post-change real HTTP check completed all `120/120` response assertions
with keep-alive reuse `105/120`: Node measured `8,817.1 req/s`, VJ source
`2,410.8 req/s` with a cold module graph and forced shutdown, and VJ native
`3,363.5 req/s` with graceful shutdown. This is a semantic regression check,
not a performance credit or a warm-start comparison.

### Worker-owned HTTP lifecycle state checkpoint — 2026-08-27

The integrated native callback now selects an explicit `NativeHttpWorkerState`
for response-sent and middleware-error records. The VM/compatibility path keeps
an explicit default state, while each future native worker can own its own
containers without changing the public request ABI. Native rate-limit state is
intentionally not moved yet because its contract is process-wide rather than
request-lifetime state. ReleaseFast build and native pipeline verification
passed `273/273`; no throughput credit is assigned. Native roots, promises,
tasks, and the handler value graph still require the same ownership migration.

### VM-owned native task admission checkpoint — 2026-08-27

Native task records now retain the `VjVM*` that admitted them. The task pump
selects only records owned by the current VM and rotates other records back to
the shared queue, while host-only calls retain the legacy owner-thread
fallback. This prevents a future worker from executing another worker's task,
but the task map, queue mutex, Promise storage, and native root registry are
still shared transitional structures. ReleaseFast build and native pipeline
verification passed `273/273`; this is an ownership correctness checkpoint,
not a multi-worker throughput result.

### Per-VM task registry checkpoint — 2026-08-27

Native task admission now maintains a VM-keyed registry in addition to the
legacy global handle index. Lookup from an active VM first resolves through its
owner registry; close removes the record from both indices, and runtime cleanup
clears both. The global index remains for cross-thread completion and legacy
handle APIs, so this is not yet a fully isolated registry or lock-free path.
ReleaseFast build and native pipeline verification passed `273/273`.

### VM-owned Promise realm checkpoint — 2026-08-27

Language Promise records now capture the `VjVM*` and the host-call context
active at creation. Derived Promises inherit the parent realm, and reaction
jobs explicitly restore that VM before invoking handlers. Promise root marking
is now requested for the collecting VM, while the public compatibility path
can still enumerate all realms. Unhandled-rejection handlers are keyed by VM
for VM-owned Promises. ReleaseFast build, C++20 runtime tests (`3459/3459`),
and native pipeline verification (`273/273`) passed. The Promise handle table
and lock are still process-shared; per-realm storage and lock reduction remain
open.

### In-flight callback payload reclamation checkpoint — 2026-08-27

Owner-loop jobs now carry an optional discard callback. Queue reset and VM
release detach queued jobs under the queue lock and invoke each discard callback
after unlocking. Promise reaction jobs release their retained derived Promise;
VM callback jobs unregister their pending root and free their payload; native
closure jobs release their retained closure and free their payload. Executed
jobs continue to use their trampoline cleanup exactly once, while borrowed
public callbacks keep a null discard callback. ReleaseFast build, C++20 runtime
tests (`3453/3453`), native pipeline verification (`273/273`), and
`git diff --check` passed. A dedicated teardown stress test and per-worker
libuv loop ownership remain open.

### Owner-aware task completion checkpoint — 2026-08-27

Active-VM task lookup no longer falls back to the global registry when the
active VM has no matching owner record. Completion and close therefore cannot
silently operate another VM's task through the compatibility index. Cancellation
now retains the future before releasing the task lock, then applies cancel and
release operations safely outside the lock, closing the previous completion /
cancellation lifetime race. ReleaseFast build and native pipeline verification
passed `273/273`; the global index, shared mutex, Promise storage, native roots,
and handler graph remain open isolation work.

### Per-VM ready-queue checkpoint — 2026-08-27

Native task admission now routes each VM-owned task into a queue keyed by its
admitting `VjVM*`; host-only tasks retain the compatibility queue. The pump
consumes only its VM queue, so it no longer scans and rotates another VM's
tasks. The global handle registry and mutex remain because completion,
cancellation, and legacy handle lookup still use them; this is queue ownership
groundwork, not final lock-free or multi-worker scheduling. ReleaseFast build
and native pipeline verification passed `273/273`.

### Global libuv lifecycle coupling audit — 2026-08-29

The prior VM-keyed task queues are necessary but do not establish independent
event-loop ownership. The current libuv bridge still has one process-global
`uv_loop_t`, one wakeup handle, one mutex, and process-global timer, work,
TCP, UDP, callback-timer, and immediate registries. `vj_vm_destroy()` invokes
the process-wide `vj_task_uv_cleanup()`, which cancels and closes every
registered operation before closing that single loop. Native task records also
still use one process-wide mutex, handle counter, and legacy global index.

Consequently, a second VM cannot yet be an independent Node-style owner: the
first VM teardown can terminate work admitted by the second, and unrelated
owners contend on the same lock and loop turn. This is a lifecycle correctness
and scalability blocker, not a tuning opportunity. NDVJ-11 must first move
each libuv loop and its handle maps into an explicit VM realm, preserve a
separate host-only realm, and make completion post only to its owning realm.
NDVJ-12 then needs a two-VM regression in which destroying VM A leaves VM B's
timer, work item, and loop alive, followed by real multi-owner listener load
evidence. No throughput claim is assigned until those gates pass.

### VM-scoped libuv teardown checkpoint — 2026-08-29

The first NDVJ-11 correctness slice records the owning `VjVM*` on timer,
worker-pool, TCP-loopback, UDP-loopback, callback-timer, and immediate records.
`vj_vm_destroy()` now calls `vj_task_uv_cleanup_vm(vm)`, which closes and
detaches only records carrying that owner; the process-wide cleanup API remains
available only for process shutdown. This removes the direct failure mode where
destroying one VM cancelled every registered task operation.

The focused two-VM regression creates a long timer in VM A and a short timer in
VM B, destroys A, drives B's libuv loop, and proves that B resolves. It passed
in `zig build test-cpp20-runtime` (`3486/3486` in the 2026-08-29 realm run),
together with the real libuv timer/pool/TCP/UDP bridge gate.

NDVJ-11 now owns one `UvRealm` per `VjVM*` (plus an explicit null-keyed host
realm). Each realm owns its `uv_loop_t`, wakeup handle, mutex, future maps, and
timer/immediate registries; close callbacks retain a direct realm pointer so
memory is released only after `uv_close` completes. `uv_queue_work` still uses
libuv's documented process-global worker pool, which is intentionally shared;
network I/O and all handle operations remain confined to each realm's loop
thread. Realm teardown cancels and drains only that realm before `uv_loop_close`.

This closes loop/registry ownership, not NDVJ-12 scaling. The remaining proof
is concurrent c1/c16/c64 multi-realm execution on macOS and Linux, with
restart/cancellation/leak checks and real listener load. No throughput claim is
assigned until that evidence exists.

### VM-owned managed-heap checkpoint — 2026-08-29

The first c1/c16/c64 realm regression was intentionally expanded beyond timer
completion: each worker allocates a managed string/array graph, performs a VM
collection, arms an owner-local timer, and then tears down its VM. The original
64-owner run did not merely show slower scaling: it corrupted the managed
object list during concurrent destruction (`VjObj` was dereferenced through an
unaligned `0x5` address). The cause was architectural. libuv had become
realm-owned, but `g_objects` and `g_bytes_allocated` still described one
process-wide managed heap.

`VjGcHeap` now owns its object chain and allocation counter. Collection and VM
teardown operate on that owner-local chain, while the exact-pointer/page index
is retained only as a mutex-protected cross-heap native-boundary validation
index. This prevents one VM from sweeping, unlinking, or accounting another
VM's objects; it is not a claim that the remaining validation index is
lock-free or throughput-neutral.

The focused C++20 runtime gate passed `3272/3272`, including c1, c16, and c64
concurrent managed-heap plus timer lifecycles. The real VJ libuv bridge gate
also passed timer, worker-pool, TCP, and UDP paths. NDVJ-12 remains open for
real listener workload on macOS and Linux, restart/cancellation evidence, and
contention attribution for the remaining cross-heap validation index.

The first precondition is now closed: native task ownership no longer uses the
first process thread that happens to touch the task API when a VJ VM is active.
VM creation registers its owner in the lightweight VM-context layer, teardown
removes that registration, and native task admission/pumping consults that VM
owner context. The host-only fallback retains its legacy owner thread. The
C++20 runtime regression creates a VM, verifies its creation thread is the
only owner, verifies another thread is rejected, and passed `3476/3476` on
2026-08-29. This removes one false global-owner dependency; it does not make
the libuv loop, its handle tables, or cancellation lifecycle VM-local.

### VM-owned microtask checkpoint — 2026-08-27

Thread-local event-loop state now tags `nextTick` and microtask jobs with their
owner `VjVM`. A drain on an active VM consumes only that VM's jobs; host-only
drains consume only host-owned jobs. Promise reaction enqueueing explicitly
uses the parent Promise's owner, including when settlement arrives from an
external callback thread. This removes same-thread cross-VM callback
execution, while queue storage and libuv host-pump lifecycle remain
transitional infrastructure. ReleaseFast build, C++20 runtime tests
(`3466/3466`), and native pipeline verification (`273/273`) passed.

### Cross-thread owner-queue checkpoint — 2026-08-27

The owner-tagged queue is now backed by a mutex-protected queue per `VjVM`, so
an external settlement thread can deliver a Promise reaction to the owning VM
thread instead of trapping it in the settling thread's TLS queue. Owner drains
pop only their own queue, and VM destruction removes its queue entry. This is
the runtime's first actual cross-thread delivery boundary; wakeup signaling,
queue reclamation for in-flight jobs, and a libuv-style async handle remain
open. ReleaseFast build, C++20 runtime tests (`3464/3464`), and native
pipeline verification (`273/273`) passed.

### libuv owner wakeup checkpoint — 2026-08-27

The cross-thread owner queue now has a libuv `uv_async_t` wakeup handle. A
foreign settlement thread signals the loop after enqueueing; the wakeup
callback itself is inert, and the owner VM drains and executes the queued job
after the loop returns. This preserves VM execution affinity while removing
poll-only discovery for a blocked `UV_RUN_ONCE` owner. Wakeup coalescing,
per-worker libuv loops, and in-flight job reclamation remain open. ReleaseFast
build, C++20 runtime tests (`3463/3463`), and native pipeline verification
(`273/273`) passed.

### Owner liveness and wakeup coalescing checkpoint — 2026-08-27

VM owner queues now have an explicit registration/liveness set. Enqueue rejects
jobs after owner teardown, and VM creation registers only after initialization
has completed; destruction removes the owner queue before freeing the VM. The
libuv wakeup path coalesces concurrent signals with an atomic pending bit and
resets it from the async callback, while failed sends clear the bit for retry.
ReleaseFast build, C++20 runtime tests (`3459/3459`), and native pipeline
verification (`273/273`) passed. Safe reclamation of callback payloads already
in flight and per-worker libuv loop ownership remain open.

### Raw frame/sink route checkpoint — 2026-08-27

The native route plan now supports an explicit exact-route handler ABI of
`(VjHttpRequestFrame*, VjHttpResponseSink*)`. The callback prepares a borrowed
request frame, invokes the handler without constructing the dynamic
`Request`/`Response` graph, and commits the response directly through the
transport sink. The first real listener rehearsal exposed and fixed a
representation-boundary bug: native aggregate integer fields are machine
integers while boxed runtime objects are NaN-boxed values; decoding a raw `-2`
native handler marker as boxed data changed it to `0` and silently selected the
legacy route path. The focused native executable now returns `HTTP/1.1 200 OK`
with `GET /native`. C++20 runtime tests passed `3203/3203`; native pipeline
passed `273/273`. This is a real ABI/correctness checkpoint, not a throughput
credit. Parameterized routes, middleware, worker isolation, and multi-round
Node comparison remain open.

### Frame request-data checkpoint — 2026-08-27

The borrowed frame ABI now exposes case-insensitive header lookup and copied
body access in addition to method/path. A real native listener exercised both
routes: `GET /native` returned the transport Host header and an empty body;
`POST /native` returned the Host header and body `hello-vj`, both with `200 OK`,
without materializing the dynamic Request/Response graph. C++20 runtime tests
passed `3210/3210`, native pipeline passed `273/273`, and the formatter lane was
not run. JSON parsing/serialization, middleware, parameter routes, and
multi-worker isolation remain open.

### Exact-route hash-index checkpoint — 2026-08-27

The native route plan now builds an immutable method/path hash index while
retaining the registration-ordered route vector for precedence and diagnostics.
Exact lookup is O(1); duplicate entries preserve first-registration behavior,
and wildcard plus `HEAD`-to-`GET` fallback remain explicit lookup probes. The
real native listener passed GET, POST, and HEAD requests after the change.
Parameterized routes, middleware compilation, worker isolation, and stable
throughput credit remain open.

### Pattern-precedence guard checkpoint — 2026-08-27

The native exact-route plan now reads the router's first-pattern boundary and
refuses to bypass an earlier parameter, wildcard, or regex route with a later
exact hash hit. This keeps the fast plan conservative and preserves Express
registration precedence; the canonical matcher remains responsible for the
pattern region. Existing native GET/POST listener verification remains green.
### Borrowed direct-request ABI checkpoint — 2026-08-27

The libhv direct callback now publishes a borrowed `VjPendingRequest` view for
the synchronous callback turn. It avoids constructing the compatibility
`PendingReq` object and duplicating method, URI, query, body, and structured
header storage before the native callback runs. The old poll path remains
owned and unchanged; the borrowed flag makes release a no-op and its lifetime
ends at callback return. The two-round ReleaseFast c16 listener measurement
completed all assertions with native throughput `4195.4` and `3903.0 req/s`,
while Node measured `9261.1` and `11047.5 req/s`; this is a transport-allocation
reduction experiment, not a stable performance credit. The remaining cost is
still dynamic Request/Response materialization and generic handler execution.

### Validated frame call-target checkpoint — 2026-08-27

The immutable native route plan now validates a frame handler's v2 ABI once at
plan construction and uses a minimal direct call entry for each request. The
checked signature lookup remains available for non-plan callers and invalid
targets; the optimized route cannot silently reinterpret a changed callable.
Real GET and POST frame routes continue to return `200 OK`, and native
pipeline verification passed `273/273`. This removes repeated call-target
validation but does not remove dynamic work from ordinary VJ handlers.

### Lazy compatibility response checkpoint — 2026-08-27

The ordinary integrated Express path now creates the compatibility `Response`
as a lazy typed object: `headers` and `locals` are materialized only when a
handler reads or writes them, while the transport response still commits
through the direct libhv writer. This is a root-aligned object-graph reduction,
not a compatibility bypass. A fresh macOS arm64 ReleaseFast c16/200 listener
comparison measured Node Express `10,755.2 req/s` versus VJ native
`3,393.6 req/s`; raw frame/sink measured Node `23,305.5` versus VJ `23,624.0
req/s`. Keep-alive reuse was `185/185` and both native lanes shut down
gracefully. The result confirms that transport is no longer the dominant gap;
ordinary Express compatibility dispatch, managed aggregate boundaries, and
JSON serialization remain open. C++20 runtime tests passed `3360/3360` and
native pipeline verification passed `273/273`; formatter was not run.

### Static shape metadata checkpoint — 2026-08-27

The native runtime now installs stable field-name metadata for the hot
`Request`, `Response`, and route shapes without allocating and copying each
name on every request. Dynamic field-name replacement remains owned and
exclusive, so this optimization does not change object mutation semantics. A
fresh macOS arm64 ReleaseFast c16/200 comparison measured VJ native ordinary
Express at `4,092.7 req/s` versus Node Express at `10,360.6 req/s`, improving
the previous VJ result of `3,393.6 req/s` by about 20.6%. This is meaningful
evidence that per-request shape setup was part of the cost, but M12 remains
open: the managed Request/Response representation, generic handler boundary,
and JSON serialization still account for the remaining gap. Formatter was not
run.

### Baseline machine-code island diagnosis — 2026-08-28

The baseline work had been prioritized by rejection frequency. That was useful
for mechanism closure, but it was not a valid wall-time model: adding shared,
GC-rooted `S_NEW` constants removed the largest rejection bucket without
producing a stable Express throughput gain. Rejection frequency is therefore a
coverage diagnostic only; it cannot select the next performance task without
time attribution.

A five-second macOS sample of the real ReleaseFast source Express listener under
sustained c16 routed traffic recorded 3,723 main-thread samples. 3,631 were
inside `vj_vm_invoke_native_tier_impl`. The dominant stack repeatedly followed
`vj_interpret` → `vj_dispatch_hook_default` → `call_direct_function` → generated
baseline code → `baseline_call_value` → `vj_vm_call_value_impl` →
`vj_vm_run_impl` → `vj_interpret`. The baseline compiler currently produces
small machine-code islands, but ordinary calls still reconstruct VM execution
and recursively re-enter the interpreter. Adding another isolated opcode can
increase compiled-function count while leaving this boundary intact.

The Node-derived correction is to optimize a continuous hot call region: stable
targets must stay in tier code across calls, stable object shapes must load
slots directly, and a failed guard must deopt once to the exact bytecode frame.
`O_GET` specialization belongs inside that design; it is not independently the
throughput strategy. Future performance tasks require sampled wall-time or
equivalent attribution before implementation. The profiler-enabled request
rate is intentionally excluded because instrumentation changed the workload;
the sample is retained only as stack evidence. Formatter remains independent
and was not run.

### Callsite feedback becomes the next architecture boundary — 2026-08-28

The next experiment made the machine-code-island diagnosis measurable rather
than inferential. Supporting full VJ truthiness for `LOG_NOT` reduced rejection
but increased the number of functions that entered baseline code and later
deoptimized. The decisive semantic bug was generic equality: the baseline
emitter guarded `BC_CMP_EQ` and `BC_CMP_NE` as integer-only operations, although
the interpreter defines them with `vj_value_equal`. Express frequently compares
nulls, strings, and managed objects, so the specialization guaranteed repeated
guard failure in otherwise hot functions.

Generic equality now calls one narrow semantic builtin from the
interpreter-compatible baseline frame. This follows Sparkplug's useful
division of labor: baseline machine code owns frame continuity while compact
builtins own complex language semantics. The change reduced first deopt trace
records from 93 to 45 across three c16/300 processes and increased completed
baseline executions from 282 to 321. The adjacent VJ source mean moved from
`5,344.7` to `6,245.5 req/s`, but larger c1/c16/c64 samples are required before
performance credit. VM regression evidence passes `97/97` on both macOS arm64
and the Linux x86_64 container.

The trace schema now records the guarded bytecode opcode. After the equality
correction, every remaining first deoptimization in one real listener process
was `guard_failure_call`. This freezes the next architecture task: collect
callsite target feedback, cache stable closure/signature identity, and cross
the call without discarding the baseline caller frame. A miss must resume the
exact interpreter frame and feed the callsite state; repeatedly deoptimizing
the whole caller is not an acceptable steady state. Object and array creation
coverage follows only after the cross-function hot region is continuous.
Formatter was not run.

### Frame reservation exposes the remaining source-VM gap — 2026-08-28

Subsequent semantic closure added shared object-field expansion, runtime type
identity, cold throw edges, and indexed array/string reads to interpreter and
baseline execution. The resulting trace was nearly rejection-free: 363
functions compiled and executed across three processes, with no deoptimization
and only three `STORE_GLOBAL` rejections. Source Express nevertheless averaged
only `7,666.9 req/s` in the c16/300 diagnostic. This is direct evidence that
compiled coverage is not the same thing as an efficient compiled call graph.

Wall-time sampling then found that each baseline child call reserved its slots
by repeatedly invoking the generic value-stack push operation. Replacing that
loop with one capacity check and bulk initialization reduced top-stack
`vj_stack_push` samples from 315 to 22 and raised the sustained `/health` sample
from approximately `15.8k` to `18.8k req/s`. The frame now initializes each
slot once. An installed baseline callee can also skip native-tier polling when
the native tier is disabled; enabling that tier retains the full feedback and
promotion controller. The VM suite passes `106/106` on both macOS arm64 and a
clean-cache Linux x86_64 container run.

The stable comparison must use a longer workload. On three ReleaseFast
c16/3000 shape rounds, Node Express averaged `37,876.1 req/s`, VJ source
Express `12,459.6 req/s`, and VJ native Express `51,747.8 req/s`; the raw-frame
means were Node `54,258.7` and VJ native `59,331.0 req/s`. This isolates the
remaining deficit to the source execution engine rather than HTTP transport or
the native Express route. Short c16/300 runs remain useful for correctness and
trace smoke only. The next architecture slices are a real
baseline-to-baseline child-frame ABI and generation-safe global binding slots,
selected by sampled wall time. Formatter remains an independent lane and was
not run.

### Allocation ownership exposes the engine boundary — 2026-08-28

The generation-safe global-binding slice removed repeated global-name hashing
and closed baseline `STORE_GLOBAL`. The first caller-published baseline child
entry also established a narrower execution contract, but its adjacent long-run
change was only `15,079.9` to `15,140.7 req/s`. This is measurement noise, not
evidence that the compiled-call architecture is complete. Calls still allocate
and publish a full generic frame and retain boxed/shared builtin boundaries.

Wall-time sampling then found 248 flat samples in per-object
`std::unordered_set` insertion during a five-second real source-Express load.
The registry existed to let native reflection reject arbitrary non-object
pointers before dereference, but its node allocation made every managed object
pay an additional allocation and free. VJ now uses a contiguous open-addressed
exact-pointer index. It preserves the safety check, handles table growth and GC
collection, and compacts tombstones without expanding on deletion pressure.
The final VM regression passes `108/108` on macOS arm64 and Linux x86_64.

After this correction, the valid three-round ReleaseFast c16/3000 means are
Node Express `37,803.2`, VJ source Express `17,240.3`, VJ native Express
`51,836.2`, Node raw frame `53,827.2`, and VJ raw frame `60,654.0 req/s`.
Compared with the immediate pre-index source result, the source lane improved
about 13.9%, but it is still about 2.19 times slower than Node Express. This is
why many local opcode optimizations did not close the product gap: VJ's native
transport and native route are already competitive, while source execution
still pays malloc-per-object GC allocation, generic boxed-value operations,
full-frame call transitions, and interpreter/shared-builtin bridges.

The Node-derived priority is therefore architectural: introduce per-VM page
ownership and young-generation bump allocation, complete a cheap compiled-call
ABI with exact deoptimization metadata, then add an optimizing tier with type
feedback, inlining, and escape analysis. The baseline tier is still opt-in via
`VJ_VM_BASELINE_TIER=1`; making a compiled warm artifact or tier the default is
a separate product decision that requires startup, compatibility, debugger,
and failure-path evidence. Formatter remains independent and was not run.

### Default tier and page-owned allocation — 2026-08-28

The previous opt-in conclusion was rejected by product-level measurement.
Node does not require application authors to discover an environment variable
before V8 enters its baseline tier; VJ must not silently ship the interpreter
as its normal warm execution mode either. Baseline compilation is now enabled
by default, with `VJ_VM_BASELINE_TIER=0` retained as an explicit diagnostic or
compatibility opt-out. The canonical Node/VJ harness explicitly enables and
records the tier so shell inheritance can no longer change the comparison.

The heap now follows the same ownership direction as modern generational VMs:
each VM owns aligned 64 KiB pages, small objects are bump-allocated, and page
metadata records exact object starts. A page-base index validates the masked
address before the bitmap is read, preserving arbitrary-pointer rejection.
Only pages, large objects, and external objects enter global indexes; ordinary
small-object allocation performs no global hash insertion.

This slice raises the final-code three-round ReleaseFast c16/3000 source result
from `16,781.6` to `18,428.7 req/s` while Node Express measures
`36,748.9 req/s`. The remaining approximately 1.99x gap is no longer selected
as an allocator
problem. Saturated stack evidence is led by baseline call transitions, full
frame publication, global-binding resolution, and interpreter/shared-builtin
bridges. The next Node-derived architecture slice is therefore the complete
lightweight baseline-to-baseline call ABI, followed by stable direct global
slots and feedback-directed optimization. Formatter was not run.

### Lightweight frame and stable-cell falsification checkpoint — 2026-08-28

The next two changes were deliberately measured as hypotheses, not assumed to
be wins. Successful baseline child calls now use a lightweight frame chain;
the interpreter call stack is materialized only for deoptimization. Active
closures are GC roots and every lightweight slot window is relocated with the
value stack. A real listener found and removed two obsolete return-boundary
slot restorations that had copied the outer generic frame into nested compiled
frames. The repaired listener completed a 3000-request c16 mixed run, and the
new three-level regression keeps generic child-frame publication at zero.
Runtime errors now walk the active lightweight chain before generic frames, and
a focused nested trace regression proves inner-to-outer function order without
duplicate materialized frames. The combined VM suite passes `112/112` on both
macOS arm64 and Linux x86_64.

Global values also moved out of rehashable table entries into stable
VM-lifetime cells. Baseline global loads and stores use the cell after the
first resolution, so table growth no longer invalidates compiled access. The
focused regression proves cell identity and value coherence across rehash.

These changes close ownership and correctness gaps but do not close the Node
throughput gap. Clean three-round ReleaseFast c16/3000 source means were
`18,422.2 req/s` after lightweight frames and `18,397.6 req/s` after stable
cells, effectively unchanged from the prior `18,428.7 req/s`. They receive no
performance credit. The result falsifies frame push/pop and global name
rehashing as individually dominant costs. Remaining source time is distributed
across the generic baseline call controller, C++ shared builtin transitions,
interpreter bridges, boxed operations, and native stdlib work. The next engine
slice must encode stable call/global metadata into generated code and introduce
feedback-directed specialization rather than continue isolated cache work.

One invalid benchmark run also revealed that readiness could be satisfied by
an unrelated stale listener after the measured child failed to bind. The
harness now probes every target port before each process start and fails closed
when it is occupied. Formatter remains independent and was not run.

### Call feedback validates the direction but exposes the tier boundary — 2026-08-28

Compiled `BC_CALL` and `BC_CALL_W` sites now carry V8-style target feedback:
direct identity, observed closure or synchronous-native target, hit/miss
counts, and monomorphic-to-polymorphic state. Validated monomorphic hits bypass
the generic value-call dispatcher, changed targets fail safely into the
polymorphic path, and all cached heap targets participate in VM root tracing.
The implementation also freezes machine-visible `VjBaselineFrame` offsets
with compile-time assertions; an initial RED run caught that placing the new
metadata pointer in the middle of the frame had broken the emitter ABI.

This is the first real feedback substrate, not an optimizing tier. A
five-round same-binary c16/3000 A/B measured VJ source at `18,931.5 req/s` with
feedback disabled and `19,491.8 req/s` enabled, a `2.96%` mean gain. The ranges
were `17,979.6..19,208.0` and `19,348.6..19,575.6`; Node Express remained
effectively fixed at `37,590.5` and `37,615.9 req/s`. VM regression passes
`113/113` on macOS arm64 and Linux x86_64, and the real source listener
completed the measured workload.

The result explains why many earlier optimizations did not materially close
the gap. They removed real local costs but left the execution topology intact:
each hot VJ function still enters `baseline_tier_invoke`, reconstructs child
activation state, crosses a C++ tier boundary, performs boxed managed
operations, and repeats shared builtin/native transitions. Sampling now places
`baseline_tier_invoke` above the reduced generic call dispatcher. Node/V8 does
not try to win this path with an ever-growing collection of local caches; its
feedback feeds tiers that inline and specialize a hot region across calls.

The next implementation boundary is therefore a VJ optimizing tier over the
existing feedback substrate: precomputed child activation, stable-call
inlining, managed-type feedback and unboxing, escape analysis, and explicit
deoptimization state. Success must be measured as a material source-listener
gain against Node Express, not merely fewer helper samples. Formatter remains
outside this line and was not run.

The precomputed child-activation prerequisite is now implemented. A call site
retains validated module/code identity, slot/local counts, and bytecode entry;
replacement invalidates the snapshot, while the VM rechecks identity before
entry and keeps the existing deoptimization contract. RED/GREEN assertions
prove both direct and dynamic hot calls use this plan.

The associated A/B is intentionally recorded as a falsification. Five-round
raw means were `18,871.8` without the plan and `19,371.0 req/s` with it, but the
disabled run's first round was an outlier. Warm-only means were `19,262.1` and
`19,295.1 req/s`, a noise-level `+0.17%`. Looking up frame metadata was not the
root cause. V8-derived feedback becomes valuable when the optimizing compiler
uses it to inline a stable callee and eliminate the activation, not when the
baseline runtime merely reconstructs the same activation from cached fields.
The next implementation must therefore introduce guarded cross-function
inlining with deoptimization state; no throughput credit is assigned here.

### Backedge hotness is an execution entry, not a threshold tweak — 2026-08-28

The first guarded direct integer-leaf inline reduced an already-hot caller by
`5.81%`, but the original two-million-iteration workload remained unchanged.
The reason was architectural: VJ promoted functions only after 32 invocations,
while the loop lived in a `main` activation invoked once. More inline patterns,
smaller child frames, or a lower call threshold could not move that execution
region out of the interpreter.

The Node/V8-derived correction is now explicit in VJ's tier topology. Taken
backward branches consume a function hotness budget. When the budget expires,
the baseline compiler emits and enters a loop-header-specific stub using the
current interpreter frame instead of waiting for another call. The entry ABI
shares locals and operand slots with the interpreter. A successful machine
return uses the same defer, upvalue, frame, module, and result semantics as a
bytecode return; a failed guard publishes the exact bytecode checkpoint and
stack depth. A 1,024-backedge retry delay prevents a type-mismatched loop from
deoptimizing on every iteration.

This changes the previously unresponsive workload from interpreter median
`2249.973 ms` to baseline median `47.052 ms`, a five-run paired median speedup
of `40.78x`. macOS arm64 and Linux x86_64 VM acceptance both pass `117/117`.
The result closes one major tier-entry defect, not the overall
Node comparison. VJ still needs managed-value feedback and unboxing, escape
analysis, explicit higher-tier frame-state reconstruction, startup/module
loading work, and real listener evidence. Formatter remains independent and
was not run.

The adjacent three-round c16/3000 macOS listener result is deliberately not
merged with the loop benchmark. Node Express measured `33,608.7 req/s` and
`84.1 ms` readiness; VJ source Express measured `17,339.0 req/s` and
`168.8 ms` readiness. VJ native Express reached `43,980.4 req/s`, and VJ raw
native reached `56,866.1 req/s` versus Node raw at `42,422.5 req/s`. The
remaining approximately `1.94x` source gap and `2x` readiness gap therefore
select boxed managed execution, shared builtin transitions, higher-tier
specialization, and module loading rather than listener transport.

### Runtime feedback belongs between interpretation and optimization — 2026-08-28

The previous VJ topology counted function invocations and then translated
boxed bytecode semantics into baseline machine code. It did not preserve the
operand-role evidence needed for representation selection. The repository did
contain an offline PGO implementation, but it was linked only with optional
codegen passes and had no VM execution producer. Treating that file as an
existing feedback tier would have been a documentation-level illusion.

VJ now follows the relevant Ignition/Maglev ownership rule: feedback is
produced by real unoptimized execution and owned by the runtime that will tier
the function. A VM allocates its manager only after a function reaches eight
calls. Until baseline compilation at call 32, binary operations record lhs,
rhs, and result representations independently. This permits the next graph
builder to ask whether an operation was stably int/int-to-int rather than
guessing from an opcode or mixing all values into one type histogram.

The implementation deliberately does not remove machine guards yet. Feedback
without SSA values, frame-state reconstruction, and deoptimization would turn
speculation into a correctness bug. The next boundary is a small CFG/SSA
mid-tier that consumes these vectors, chooses representations, and attaches an
interpreter state map to every speculative or side-effecting node. Only after
that exists may VJ keep values unboxed or inline across an activation boundary.

### Managed-array fast paths validate the boundary model — 2026-08-28

The next slice tested the machine-code-island diagnosis against a common
managed operation rather than adding another cache. Baseline `A_GET` previously
called a C++ semantic helper, while `A_SET` rejected the whole function. The
arm64 and x86_64 emitters now keep array reads and writes inside generated code
when the value tag, object kind, integer index, normalized negative index, and
bounds guards all succeed. A failed guard resumes the interpreter at the exact
pre-mutation bytecode state; string indexing and invalid indices retain the
language semantics instead of being approximated by the fast path.

This isolated boundary removal is profitable. With closure tiering disabled,
a deterministic nine-pair real VJBlog listener A/B measured a `1.0417x` median
throughput ratio, `1.0712x` after excluding the first cold-filesystem pair, and
seven of nine improving pairs. Median p50 and p95 latency ratios were `0.9166`
and `0.9493`. Under the experimental closure tier, enabling the array path
measured `1.2712x`, and mechanism tracing removed both remaining `A_SET`
compile rejections. However, the complete closure-tier A/B still measured only
`0.9447x` median throughput (`0.9601x` warm-only), so closure tiering remains
off by default and receives no product credit.

This result explains the apparent contradiction between many successful local
optimizations and the remaining Node gap. Removing one frequent helper can
produce a measurable gain, but VJ still lacks a continuous optimized managed
region: hot calls cross baseline controllers, boxed values cross C++ helpers,
and there is not yet an SSA optimizing tier that consumes runtime feedback for
unboxing, stable-call inlining, escape analysis, and explicit frame-state
reconstruction. Future work must be selected by attributed wall time and must
win a trace-free real-listener A/B. Rejection counts and compiled-function
counts remain mechanism diagnostics only.

The VM suite passes `136/136` on macOS arm64 in Debug and ReleaseFast. An exact
x86_64 W^X executable regression exposed and fixed independent tag-mask and
payload-mask errors in the new emitter and now executes the guarded negative
index load successfully. The full Linux x86_64 container run remains open: its
Rosetta-hosted Zig `build-lib` stopped making progress after dependency
compilation and was terminated rather than reported as acceptance. Linux real
listener and unrestricted randomized Node/VJ comparison also remain open.
Formatter remains independent and was not run.

### VM Request lazy materialization slice — 2026-08-30

The source/VM HTTP path previously constructed all 19 typed Request fields
before entering the handler. The VM now has a shape-stable lazy field source:
request fields are named and allocated once, while headers, query parameters,
cookies, body value, route, and derived strings are materialized only when a
field is read. The source owns the pending request until the object is
collected; GC marks only materialized fields, and VM getter, threaded
interpreter, and baseline getter all use the same materialization boundary.
Lazy objects reject shape growth instead of producing an invalid field map.

Verification: `zig build --cache-dir /tmp/vj-zig-cache.YJOQT6`
passed; `zig build --cache-dir /tmp/vj-zig-cache.YJOQT6 test-cpp20-runtime`
passed `7478/7478`; a VJBlog source c4/30 listener smoke returned `30/30`
HTTP 200 responses with graceful shutdown. This is a correctness and
allocation-boundary slice; the cold source startup remained `7358 ms`, so no
startup performance credit is claimed until module snapshot/cache work is
implemented. Formatter remains independent and was not run.

### Mid-tier direct-call terminal-state checkpoint — 2026-08-30

The direct-call helper had adopted the three-state contract (`success`,
`deopt`, `terminal error`) but one baseline-child error branch still returned
the legacy boolean `false` value. Since `false` is numerically the recoverable
deopt state, a real child failure could be retried as if it were a tier miss,
polluting deoptimization counts and potentially replaying a failed boundary.
That branch now returns the terminal value `2`, preserving the same contract as
native-tier and interpreter errors. `zig build test-cpp20-runtime` passes
`7526/7526`. This closes a correctness/telemetry root cause only; it receives
no throughput credit until the continuous managed handler region is measured.
Formatter remains independent and was not run.

### Route-plan validated ordinary-handler target checkpoint — 2026-08-29

The native route plan now validates an ordinary two-aggregate handler once at
plan construction and retains its target pointer. Requests use that validated
v1 target directly; handlers that do not satisfy the stable ABI still use the
canonical checked dispatcher. This moves signature/target validation out of
the steady-state path, following the same monomorphic-call principle used by
V8 tiers, without changing the public handler contract.

The change compiled successfully and `zig build test-cpp20-runtime` passed
`7782/7782`. A fresh ReleaseFast VJBlog listener A/B (c16/90, two rounds,
graceful shutdown) completed all requests with exit code 0. The measured pairs
were baseline `1250.8` and `1459.5 req/s`, versus mid-tier `1118.5` and
`1126.6 req/s`; mid-tier still showed four deoptimizations per round. Because
the baseline itself was not materially above the prior range, this slice gets
correctness credit but no throughput credit. The result narrows the remaining
owner to managed handler execution, object materialization, and deoptimization
rather than dispatch lookup. Formatter remains independent and was not run.

### Node/V8 mechanism audit and next implementation boundary — 2026-08-29

The current source-versus-Node gap is now explained by the execution topology,
not by a missing isolated opcode. The primary references confirm four
mechanisms that must be copied as one design:

| Node/V8 mechanism | Source invariant | VJ implementation consequence | Acceptance evidence |
|---|---|---|---|
| Ignition register bytecode | The interpreter keeps operand roles explicit and feeds the same bytecode contract to later tiers | VJ must preserve bytecode-PC, value-role, and stack-map identity from interpretation through optimization; a helper-only rewrite is insufficient | identical bytecode result, feedback, and exact-PC deopt |
| Sparkplug baseline | Baseline compilation is cheap enough to apply broadly and does not require a generic call back into the interpreter for every operation | VJ baseline entries must remain useful across ordinary managed operations; unsupported edges are guards, not normal request-path transitions | warm-up curve, baseline residency, no per-call interpreter re-entry |
| Maglev SSA mid-tier | A CFG/SSA IR uses runtime feedback, representation selection, liveness, and frame-state metadata | VJ needs a real managed-value mid-tier for Request/Response/JSON and stable calls, not more hand-coded machine-code islands | stable-shape inlining, unboxed primitive slots, one exact deopt |
| Inline caches / hidden classes | A stable receiver map reduces repeated property lookup to a shape guard plus direct field access | VJ Request/Response shapes need immutable IDs, field offsets, mutation invalidation, and generated mono/poly field loads | mono/poly shape workload, mutation fallback, allocation and latency attribution |
| Tiering interrupt budget / OSR | Hot code can tier while already executing, with bounded promotion work and deoptimization back to bytecode | VJ must promote hot handler regions and loop bodies without blocking the owner loop; compilation and install need an explicit budget | owner-loop lag, compile/install time, OSR and deopt parity |
| libuv owner loop and worker pool | Handles belong to one loop owner; blocking work is queued and completion returns to that owner | VJ must keep transport, frame ownership, VM callback execution, and worker completion on explicit owner boundaries | c1/c16/c64, slow reader, cancellation, shutdown, cross-owner safety |

This audit changes the implementation order. The next work is not another
rejection-count reduction. It is:

1. Build a continuous hot handler region that can contain route dispatch,
   ordinary VJ calls, managed field loads, and JSON response construction.
2. Add a feedback-vector record for each call/field site: receiver shape,
   target identity, operand representation, miss state, and deopt PC.
3. Lower stable primitive and frame fields to typed slots, retaining a checked
   generic path for misses and escaping values.
4. Add an SSA frame-state map and one shared deoptimizer for baseline and
   mid-tier code. A compiled child activation that immediately re-enters
   `vj_interpret` does not count as continuity.
5. Measure the result with trace-free randomized real-listener rounds. A
   function-level speedup or increased compiled-function count cannot close
   the HTTP row.

The current evidence already rules out two tempting substitutions: raw/native
HTTP is faster than the Node control on the measured workload, and removing a
frequent baseline rejection did not improve source throughput. Therefore the
owner is the managed handler call graph and its representation boundaries.
The formatter remains an independent auxiliary-tool lane and is excluded from
this runtime acceptance path.

### Cold source startup attribution checkpoint — 2026-08-29

A one-round VJBlog baseline run with an isolated empty run cache reached
readiness in `6554.96 ms`, while all 30 API requests completed successfully.
The startup trace/output attributed the work to rebuilding 51 module-cache
entries: approximately `5108.39 ms` worker compilation, `9950.90 ms` IR,
`1013.80 ms` bytecode, and `124.04 ms` split-image materialization. These
phase counters intentionally overlap across workers, so they are not summed
into wall time; the evidence nevertheless identifies source compilation and
IR construction as the cold-start owner. Listener/VM micro-optimizations are
not selected from this result. The fix owner is a validated packaged entry
artifact or a reusable compiler-produced code/IR image, with invalidation and
relocation checks; a cache hit must be measured separately from a cold build.
Formatter remains independent and was not run.

The first packaged-image rehearsal completed on 2026-08-29: the CLI emitted a
single linked bytecode image for the VJBlog API with 83 modules, and direct
execution served both `/health` and `/api/posts?page=1` successfully against
an isolated migrated database. The rehearsal also found that the current
artifact does not carry VJBlog's external package assets: placing the image in
another directory requires `VJBLOG_PACKAGE_ROOT` to locate `config/` and
`src/api/`. Treat this as an artifact relocation/packaging contract gap, not a
listener or VM-startup regression.

### Baseline tier paired listener checkpoint — 2026-08-29

A real 30-request, concurrency-16 paired listener run completed with the
application's normal rate limit intact. Baseline tier compiled 110 functions,
executed 94 compiled entries, and performed 16 OSR executions in both arms.
The inline-off arm measured `239.84 req/s` with p50 `63.88 ms`; inline-on
measured `246.63 req/s` with p50 `62.70 ms`. The roughly 2.8% throughput change
is not evidence of a Node-class execution-path closure: compilation and entry
counts were unchanged, and the managed handler graph still crosses separate
activations. A previous 100-request trial hit the product's intentional `429`
rate limit and is excluded from performance evidence.

The VM call boundary was then tightened: `vj_vm_call_value` keeps up to eight
copied arguments in a fixed stack array and allocates a vector only for wide
calls or variadic expansion. This removes the unconditional per-closure
vector allocation while preserving the stack-reallocation safety contract.
`zig build` passed. The focused `test-vm` execution remains blocked by the
pre-existing macOS backend artifact failure (`built for macOS 26.6.2` and
missing `@rpath/libvj_application_runtime.dylib`). A fresh listener smoke run
returned `30/30` HTTP 200; one round is retained as correctness evidence, not
as a performance claim.

### Wrapper activation trace checkpoint — 2026-08-29

A fresh ReleaseFast `/health` listener trace with 300 requests at concurrency
16 returned `300/300` HTTP 200 responses. The hottest stable wrapper,
`stdlib/std/string.vj::hasText`, reached `4,096` baseline executions with
`3,806` child executions, `4,095` call hits, and one miss. Its inner native
`_string_len` target was monomorphic, but the wrapper itself still crossed a
child activation on nearly every call. This is direct evidence for the
continuous-region task.

The first fixed-shape recognizer did not match the actual bytecode and received
no credit. It has now been replaced by a local/operand-stack data-flow matcher
that accepts compiler-generated temporary locals and both narrow/wide load
forms. The resulting guarded native-predicate path passed a dedicated VM
regression and the real listener trace: `hasText` child activations fell from
`3806` to `6` over the same 300-request c16 sample, with `300/300` HTTP 200
responses. The generic fallback remains authoritative for every miss.

### Native-tier source-graph admission checkpoint — 2026-08-29

Enabling `VJ_VM_NATIVE_TIER=1` exposed a cache ownership bug: the CLI skipped
the bytecode-pack seed but still hydrated the installed semantic interface
pack. That pack contains interfaces, not the complete AST/IR needed to rebuild
dependency native entries, so the source graph could reach
`stdlib/express/app.vj::createApp` as an unresolved runtime binding. The fix
makes native-tier admission symmetric: native-tier runs bypass both installed
packs and compile the complete source graph with retained IR; ordinary runs
retain the fast pack path.

ReleaseFast verification rebuilt the complete graph (`55` modules), started a
real listener on `39222`, returned HTTP 200 for `/health` and
`/api/items/42`, and stopped cleanly. This closes the cache/pack correctness
bug only; it does not close the managed source throughput gap or prove V8
tiering parity.

### Mid-tier child dispatch checkpoint — 2026-08-29

The first managed-call audit found that mid-tier known closure and direct-call
helpers skipped baseline when native tiering was enabled, then unconditionally
fell through to the generic `vj_vm_call_value_impl` entry. That erased the
benefit of an already-installed native child and made the apparent tier a
collection of disconnected machine-code islands. Mid-tier calls now attempt
the VM-owned native entry first; `NotHandled` preserves the existing baseline
or generic fallback, while native errors remain terminal. The focused dynamic
tiered-callee regression passes `1/1`, and ReleaseFast builds successfully.
This closes dispatch selection only; cross-function graph inlining and the
real-listener source throughput gate remain open.

### Mid-tier suspended-call state checkpoint — 2026-08-29

The managed-call boundary previously collapsed a recoverable
`VJ_RESULT_AWAIT_SUSPENDED` result into the same false/error state used for a
terminal runtime failure.  That made the generated mid-tier call edge report a
request failure instead of deoptimizing into the owner VM with its pending
continuation intact.  Value calls and direct calls now use an explicit
three-state ABI (`success`, `deopt`, `error`) in both the x86-64 and ARM64
emitters.  `zig build test-cpp20-runtime` passes `7529/7529`, and a fresh
ReleaseFast VJBlog c16/30 A/B completes `30/30` requests and exits cleanly in
both modes; the previous mid-tier `socket hang up` is gone.

This is a correctness/deoptimization closure only, not a performance gain.  In
that same run baseline-only measured `251.3 req/s`, while the experimental
mid-tier measured `151.5 req/s`, with 3 deoptimizations.  The remaining cost is
the managed route region's repeated frame materialization and helper-boundary
crossing; the next work is continuous managed-region lowering and stable
representation selection, not enabling the mid-tier by default.

A rebuilt ReleaseFast artifact was then tested with the same c16 workload and
90 requests per arm.  Both arms completed `90/90` requests and exited cleanly;
the baseline arm measured `1,156.6 req/s`, and the mid-tier arm measured
`1,008.2 req/s`, with 5 deoptimizations and 175 mid-tier compilations.  This
longer sample confirms that the tri-state fix removes the connection failure,
while the remaining approximately 13% loss is steady tier overhead rather than
the old suspended-call correctness defect.

The tier trace now reports compile and deoptimization totals separately.  A
fresh ReleaseFast replay recorded baseline `1,370.1 req/s` with `2.868 ms` of
baseline compilation and no deoptimization; mid-tier recorded `1,110.9 req/s`
with `11.522 ms` of mid-tier compilation and 5 deoptimizations.  The trace
breakdown confirms that compilation cost is too small to explain the full gap;
the dominant open owner remains execution-time managed-region overhead.

### Negative tiering decision fast path — 2026-08-29

A c16 source A/B showed that enabling the experimental native tier can be
slower than the ordinary source lane. In a fresh one-round 600-request sample
after rebuilding the reverted implementation, Node measured `16,480 req/s` and
VJ source with native tier measured `7,685 req/s`; an earlier ordinary-source
control measured `14,738 req/s`. The cause is not network transport: managed
functions outside the current scalar ABI still incur native-tier dispatch and
asynchronous promotion/fallback overhead without entering one continuous
region. The negative-decision fast path remains semantically safe, but these
numbers are diagnostic only and receive no performance credit. The next fix is
the managed ABI/region itself, not another threshold adjustment.

### Tagged managed-entry ABI checkpoint — 2026-08-29

The native metadata already had categories for raw strings and aggregate
handles, but `any` was implicitly treated as a scalar default and its return
value was reconstructed as an integer. That was not a valid managed ABI: it
could lose NaN-box tags or confuse raw pointers with `VjValue` bits. Category
`7` is now reserved for the complete NaN-boxed `VjValue.bits` contract at both
parameter and return boundaries. The VM packs and restores the exact 64-bit
word, while native-tier admission permits only `any` copy leaves; dynamic
operations, runtime calls, aggregates, and closures remain rejected until
their ownership/safepoint protocol is implemented. The end-to-end managed-ABI
regression builds an `IR_TYPE_ANY` identity function, promotes it through the
VM and LLVM worker, then verifies null, bool, int, and double values return
with identical `VjValue.bits`; `zig build test-cpp20-runtime` passes
`4517/4517`, and the promotion trace reports success. The admission root
cause found by that test was that `IR_RET` carrying `any` was classified as a
managed instruction; return boundaries are now admitted with copy leaves.
This is the first managed ABI slice, not yet Express-region support or
throughput credit.

The next field-read slice admits `IR_STRUCT_GET` when its result is `any`.
Minimal JIT lowering now declares the selected direct runtime edge on demand,
and native JIT linking explicitly maps every resolver-found external. The
focused C++20 runtime test drives a promoted managed field-read function and
checks the object bits, field index, and tagged return through an observable
ABI fixture; `zig build test-cpp20-runtime` passes `6454/6454`. This proves
managed field-call lowering and symbol binding, not yet the production
dynamic-object lifetime/GC contract or Express throughput. The corresponding
field-write slice now declares `vj_rt_object_set_field` on demand in minimal JIT
lowering and verifies object/index/value tagged bits reach the resolved runtime
symbol; the same focused lane passes `7696/7696`. Both slices remain ABI and
symbol-binding evidence only until the production object lifetime, safepoint,
and GC-root contract is exercised.

The first direct-call slice is now similarly bounded: native admission accepts
only an `IR_CALL` whose target resolves by name to a same-module, synchronous,
non-variadic, non-capturing leaf with scalar/`any` ABI types and no nested call
or closure operation. A focused VM→LLVM→JIT regression executes a local `any`
helper and preserves exact tagged bits; `zig build test-cpp20-runtime` passes
`7568/7568`. Runtime/interface/dynamic calls remain rejected until their
managed ownership and safepoint protocol is implemented, so this is not yet
general call inlining or Express throughput evidence.

The promoted-entry boundary now also supports runtime argument scopes. The VM
passes the original managed-value words to resolver-provided begin/end hooks
for the entire native call, so runtime allocations cannot observe an
unretained argument window. CLI and linked-artifact runners resolve these hooks
from the same runtime symbol provider. The focused managed field-write test
proves balanced scope entry/exit (`test-cpp20-runtime`: `7977/7977`), while
allocation-triggered production GC and listener evidence remain required.

### Process shutdown ownership is part of the reactor contract — 2026-08-29

The first VM-owner HTTP reactor correctly kept VJ closures on the VM-owning
thread, but a source-listener benchmark still had to force-kill the process
after `SIGTERM`. This was not an HTTP transport or polling timeout problem.
`bin/vj` links the standalone native runtime archive for its in-process native
tier, while `libvj_application_runtime` also contained a shutdown-state
implementation. The CLI signal handler therefore set one process-local flag;
the optional network backend had been injected with a callback bound to the
other flag.

Network-backend loading now resolves the process provider first and injects
that exact `requested`/wakeup pair. A linked host without an executable
provider safely uses its application-runtime provider. This is a lifecycle
ownership boundary, not a transport fast path. The focused Debug c16/100
mixed-route diagnostic exited with `shutdownForced=false`, exit code `0`, and
`27.10 ms` shutdown for VJ source; the linked VJBlog listener gate also passed
with the VM-owner reactor trace. The same one-round diagnostic measured Node
Express at `8,713 req/s` and VJ source Express at `1,059 req/s`; it is not a
competitiveness result, but it validates that the remaining gap is no longer
masked by a forced shutdown. Formatter remains independent and was not run.

### ReleaseFast source-versus-native re-audit — 2026-08-29

A fresh three-round c16/3000 comparison was run after the latest VM/frame
changes, using the same benchmark harness for Node, VJ source, VJ native, and
raw-frame controls. The ReleaseFast CLI source lane reached `14,446.8 req/s`
versus Node/Express at `31,019.2 req/s`; the VJ native executable reached
`52,189.0 req/s`, and the raw-frame native control reached `53,339.3 req/s`.
The source lane therefore remains about `2.15x` behind Node on this workload,
while the native and raw-frame lanes are not the limiting boundary.

This re-audit changes the next owner decision: transport, keep-alive, and
native response commit are no longer the primary hypotheses. The remaining
work is a continuous source execution tier that can carry managed values,
ordinary calls, strings, JSON, and frame-state reconstruction without falling
back through the interpreter for each boundary. A Debug run that forced the
experimental mid-tier into the same source lane produced a `socket hang up`
under c16, so that tier remains experimental until its re-entry and
deoptimization contract is proven. Formatter remains independent and was not
run.
