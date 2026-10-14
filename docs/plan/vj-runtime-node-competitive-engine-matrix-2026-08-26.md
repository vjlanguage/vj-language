# VJ Runtime and Express Competitiveness Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Single-load artifact handoff, 2026-09-14: adjacent prepared, linked-image,
and linked-bytecode selection now transfers the validated module to the runner
instead of destroying it and deserializing the artifact again. Debug and
ReleaseFast artifact-selection checks pass, including a native control build;
the focused trace records exactly one prepared-image deserialize event. A
matched ReleaseFast VJBlog probe recorded `2458.543 ms` source cold readiness
and `213.717 ms` prepared-image readiness at concurrency one. This is startup
ownership evidence only, not full heap snapshot equivalence, complete Node
parity, Linux acceptance, or GA. [Evidence](evidence/vj-v8-single-load-artifact-handoff-2026-09-14.md).

Owner-local Response status transition, 2026-09-14: lazy Response frames now
use a versioned native status-clone binding before the public immutable
aggregate path. The focused lifecycle regression proves status, identity,
request preservation, source-frame laziness, and ordinary-response fallback;
the VM suite passed `404/404` across `17/17` build steps, and Debug/ReleaseFast
build and lifecycle runs passed. This is one P4-03 Response boundary only, not
continuous Request/Response/JSON/database lowering, Node parity, or GA
completion.
[Evidence](evidence/vj-v8-owner-local-response-status-2026-09-14.md).

Mid-tier publication lifetime, 2026-09-14: the VJ VM now closes the
machine-code active lifetime immediately after the actual entry returns, so
the owner-thread poll can publish a completed replacement without a false
active-frame rejection. Fresh linked ReleaseFast VJBlog `/api/posts` traces
recorded asynchronous publication rejection counts of `0/0` across two
enabled rounds, with `12/11` successful asynchronous completions; the VM suite
passed `404/404` across `17/17` build steps. This is a publication-boundary
correction, not continuous Request/Response/JSON/database lowering, startup
image acceptance, Node parity, or GA completion.
[Evidence](evidence/vj-v8-mid-tier-publication-lifetime-2026-09-14.md).

Residual-call tier dispatch, 2026-09-14: residual direct and known managed
calls now select the callee's current published tier through the owner-thread
call bridge. A callee mid-tier publication no longer invalidates and requeues
valid parent code through the global dependency generation. The focused VM
suite passed `404/404` tests across `17/17` build steps; the real linked
ReleaseFast VJBlog `/api/posts` c16 trace recorded zero
`stale_feedback_dependency` events and reduced enabled-run mid-tier compile
time from `44.65 ms` to `29.35 ms` in the paired diagnostic sample. This is
an invalidation-boundary correction, not continuous managed-value lowering,
startup-image acceptance, Node parity, or GA completion.
[Evidence](evidence/vj-v8-residual-call-tier-dispatch-2026-09-14.md).

Tagged-field admission update, 2026-09-06: field payload type variation no
longer blocks otherwise representable tagged operations. The focused
red/green machine-code test covers mutation, GC, and guard behavior. The fresh
mixed middleware run validates 1,500 bodies across five clean exits; the
three framework callers now schedule but fail closure construction (two)
or machine-code budget (one). Remaining feedback rejections are two. Next is
mid-tier closure construction, not a blanket budget increase. No framework
mid-tier execution, throughput, full-suite, or P4-03 completion credit.
[Implementation and product events](evidence/vj-tagged-field-admission-2026-09-06.md).

Exact admission attribution, 2026-09-06: a Debug LLDB mixed-request run
captures all five shared-feedback failures. Three framework callers fail
80% dominance on null/object field loads/stores, the JSON helper on
null/integer, and the next callback on closure-instance identity churn for
one shared code body. The next owner is representation-aware nullable-field
admission after executable guard/GC tests; closure handling remains separate.
The run validates 300 bodies at c16 and exits zero. No performance or P4-03
completion credit. [Captured fields](evidence/vj-shared-feedback-rejection-fields-2026-09-06.md).

Branch-feedback layout, 2026-09-14: the mid-tier now uses a clearly dominant
conditional branch observation to choose the hot fall-through body while
keeping semantic successor numbering stable for phi and deoptimization
recovery. The focused VM regression and the full `404/404` VM suite across
`17/17` build steps passed. A ReleaseFast linked VJBlog `/api/posts` c16
steady-state A/B with trace disabled improved mean throughput from `15,563.9`
to `16,903.7 req/s` (`+8.6%`) and improved p50/p95 from `1.001/1.177 ms` to
`0.921/1.088 ms`; trace-enabled runs showed only `+2.2%` and about `44.6 ms`
of mid-tier compilation. This is a bounded V8-aligned layout increment, not
managed-value-region, startup-image, or GA completion.
[Evidence](evidence/vj-v8-baseline-field-feedback-2026-09-14.md).

Baseline feedback continuity, 2026-09-14: the baseline object access owner now
publishes `BC_O_GET` and `BC_O_SET` shape, field-index, and value observations
for the mid-tier. The focused VM regression passed `403/403` tests across
`17/17` build steps and the real ReleaseFast VJBlog gate remained healthy. The
current VJBlog graph still has 18 lazy managed field boundaries, so this is a
feedback-input correction rather than completion of the managed-value region
or a product-throughput claim. [Evidence](evidence/vj-v8-baseline-field-feedback-2026-09-14.md).

Wide-call feedback update, 2026-09-06: bounded prefix sampling replaces
synthetic megamorphism while preserving full arity, tagged tail values, and
target guards. Two focused Debug tests pass, including actual mid-tier code.
Fresh ReleaseFast middleware verification passes all 1,500 checked responses
and five clean exits, but all five shared-feedback admission rejections
remain. Exact rejecting operation/role attribution is next. The pre-existing
full-VM loop assertion and P4-03 remain open; no performance credit is claimed.
[Implementation and verification](evidence/vj-wide-call-feedback-repair-2026-09-06.md).

Historical source-tier attribution before the bounded-prefix repair, 2026-09-06:
an explicit-mid-tier middleware diagnostic
records optimizing execution in leaf handlers, but shared-feedback admission
rejects real dispatch/middleware callers. The observed 29-argument dispatch
call exceeds the collector's eight-argument profile and triggers synthetic
megamorphism. Bounded wide-call feedback, captured-target attribution, and
admission reconsideration remain open; no default-policy change, throughput
credit, or P4-03 closure is claimed. [Retained trace and next contract](evidence/vj-source-mid-tier-admission-2026-09-06.md).

Lane qualification: the 25,706 req/s native Express measurement explicitly
sets route planning to 0; the integrated runtime enables planning by default.
Fresh shape and passthrough-middleware profiles with planning enabled each
record 301 borrowed-frame entries and no managed materializations/handler calls.
Do not conflate this covered specialization with general handler or source/VM
closure. [Attribution and profiles](evidence/vj-handler-lane-attribution-2026-09-06.md).

P4-03 update, 2026-09-06: fixed response fields now expand even when an array
has later consumers. Borrowed kind 3 and lifetime tracking are retained;
recursive direct consumption requires explicit per-field proof. VM/fresh O2,
the 5/5 selected native pipeline, runtime suites, and a 200-body populated
VJBlog regression pass. This does not establish a throughput gain or P4-03
completion. [Contract and verification](evidence/vj-borrowed-response-array-lowering-2026-09-06.md).

> Baseline revalidation, 2026-09-06: historical c16/3000 numbers in M09/M12 are
> not current acceptance. Exact callable/signature registration fixes the
> reproduced raw-native HTTP 500. The final three-round run validates 45,000
> responses and 15 clean exits; raw native averages 59,606 req/s, ordinary
> native Express 25,706, and Node Express 35,899. The ordinary managed-handler
> gap remains open. This supersedes the failed-rerun warning, not P4-03 or
> randomized performance acceptance. See [the implementation and measurements](evidence/vj-exact-callable-signatures-2026-09-06.md).

**Status:** Active at P4-03 managed-value lowering, with P4-02 real feedback
evidence still open for native AOT allocation instrumentation and a complete
cold/warm/hot route-level artifact
**Objective:** Make VJ applications start and serve HTTP workloads at least as
  well as Node.js and Express on a controlled benchmark, then exceed the Node
  baseline on explicitly measured axes.

**Audit and committed schedule:**
[`vj-runtime-node-competitive-reverse-schedule-2026-09-02.md`](vj-runtime-node-competitive-reverse-schedule-2026-09-02.md)

This is a performance and runtime-engineering plan. It does not replace the
language foundation, native workflow, C++20 migration, or VJBlog SSR-removal
authorities. It owns the runtime/application-start path and the VJ Express
product path.

## 1. Current engine inventory

| Layer | Current implementation | Role | Current gap |
|---|---|---|---|
| Host runtime | C++20 `bin/vj` | Process, VM, native ABI, GC, CLI | One binary serves as compiler driver and application runner |
| Source compiler | Lexer/parser, semantic analyzer, IR, bytecode emitter | Converts VJ source into executable representations | Source compilation is still on the `vj run` startup path |
| Bytecode engine | VJ VM/interpreter with authenticated entry/dependency split images | Executes VJ bytecode and dependency initializers without startup relinking | Application entry source still compiles on its first development run; production entry delivery remains M18/M25 |
| Native engine | LLVM/native codegen, opt-in in-process callable tier, and native linker | Explicit AOT object/executable build path plus a tested in-process callable function with contract-derived external-symbol registration; `VJ_VM_NATIVE_TIER=1` can promote eligible source-run functions after the measured threshold | Parameterized promotion now covers fixed arities 0–6 with signature metadata and scalar/aggregate return categories, but Express Request/Response promotion remains open because the hot path still crosses managed aggregate and generic-call boundaries; retained cross-module graph linking, cold-start cost, and release policy remain open |
| Module engine | Persistent per-module cache, installed semantic image, and stdlib/VJ Express aggregate image | Reuses unchanged application modules and ships the dependency closure as a deployment artifact | Release macOS ARM64 `vj-server` now embeds the application runtime in single-file mode; VM stdlib registration uses capability masks, and linked VM loading lazily materializes unqualified private helpers while preserving exported/qualified/initializer bindings. Runtime-state snapshotting and capability-specific application-entry packaging remain open |
| HTTP transport | C++ HTTP protocol owner over libuv through the stable network ABI | Socket, HTTP parsing, polling, response writing | Buffered keep-alive readiness regression is closed by a real-socket VM/native test and a fresh VJBlog load matrix; broader controlled throughput and tail-latency acceptance remain open |
| Express framework | VJ modules under `stdlib/express/` | App, router, middleware, request/response, server lifecycle | Same-unit interface wrappers can now be lowered to direct IR calls; framework dispatch still needs profiling, managed-value specialization, and workload evidence |
| VJBlog | `vjblog/api.vj` plus React/Vite client | Reference separated product | `make vjblog-dev-full` now auto-selects a manifest-backed native API when present; `VJBLOG_RUNTIME_MODE=vm` preserves explicit source/VM development; application snapshot restore and equivalent Node VJBlog baseline remain open |

## 1A. Node reference mechanisms audited

The comparison target is not a claim that every Node application is already
precompiled. Ordinary Node startup still loads the entry module and lets V8
produce executable representations; Node also provides optional persistent
compile cache, startup snapshots, and single-executable application paths.
Those mechanisms must be compared with the corresponding VJ mode explicitly.

| Node mechanism | Reference implication for VJ | Matrix coverage |
|---|---|---|
| V8 Ignition, Sparkplug, Maglev, and TurboFan tiers | Separate cold interpreter startup from hot-code optimization; measure tier-up cost and steady-state benefit | M08-M09 |
| CommonJS/ESM module loading and module/compile cache | Cache identity must be content/toolchain based, with safe invalidation and no accidental timestamp churn | M05-M07 |
| Event loop plus worker pool | Define non-blocking I/O, callback scheduling, fairness, cancellation, backpressure, and CPU-work offload; do not benchmark only socket throughput | M11, M21-M23 |
| Node HTTP streaming and connection lifecycle | Test streaming bodies, chunked transfer, keep-alive, aborts, timeouts, limits, and response backpressure without buffering whole messages | M11-M12, M24 |
| SEA, V8 code cache, and startup snapshot | Define whether VJ ships a bytecode/native artifact, an embedded asset bundle, serialized runtime state, or all three; record same-target invalidation limits | M04-M05, M18, M25 |
| Express middleware and routing contract | Verify order, `next`, error middleware, mounted routers, async/Promise rejection, request/response semantics, and maintained ecosystem scope | M13-M16, M27 |
| Node diagnostics and profiling APIs | Measure event-loop lag, CPU, allocations, GC pauses, startup phases, and tail latency with stable machine-readable evidence | M10, M19, M26 |

## 2. Baseline evidence and limits

The current user-observed cold path is:

| Phase | Observed value | Source of evidence |
|---|---:|---|
| Native stdlib build | about 7 seconds | `make vjblog-dev-full` terminal trace |
| VJ API module graph | about 59 seconds for 81 modules | `Initial module graph ready (rebuilt=81)` |
| Entry relink | about 3 seconds | `Entry relink complete` |
| Listener | starts only after compilation | `Listening on http://localhost:3101` |
| Warm cached direct run | about 2.3 seconds in the current checkout | `Phase 1: Reusing cached bytecode` measurement |


Detailed measurement history through Stage12.202 is preserved in
[`archive/vj-runtime-node-competitive-engine-matrix-history-through-stage12.202-2026-09-02.md`](archive/vj-runtime-node-competitive-engine-matrix-history-through-stage12.202-2026-09-02.md).
This active matrix records current bounded status only; new checkpoint prose
belongs in design/evidence documents and is linked from the affected row.

## 3. Matrix

| ID | Area | Required outcome | Evidence gate | Status |
|---|---|---|---|---|
| VJ-ENG-M01 | Benchmark truth | A reproducible Node/Express and VJ/Express benchmark harness measures cold start, warm start, time-to-listen, memory, throughput, p50/p95/p99 latency, and shutdown | `run_node_vj_http_benchmark.sh` now measures Node, VJ source, and build-once/run-many VJ native executable with explicit native `--opt` (default O2), p50/p95/p99, throughput, RSS, readiness, and shutdown fields. `BENCHMARK_CONCURRENCIES` runs c1/c16/c64 or another declared list through one build and emits grouped means/minima/maxima; the singular variable remains available for focused runs. Native rounds retain startup trace events and `runtimeTimeToListenerMs`, separating VJ-internal time-to-listen from outer process observation. Full statistically sufficient rounds, cold-filesystem/packaged runs, and broader workload coverage remain required | [ ] |
| VJ-ENG-M02 | Startup phase model | Compiler, cache load, VM initialization, runtime initialization, and listener time are separately measured | `VJ_STARTUP_TRACE_FILE` records source, semantic-image hydration, installed-pack materialization, split-image load, cache load, dependency/entry VM load, dependency initialization, execution, and real listener phases; native artifacts record their separate process/runtime/listener lifecycle. The gate rejects cold or warm split-image startup that re-enters aggregate linking. The semantic pack authenticates producer file identity and compile-input content: an unchanged installation avoids rereading the 98 MiB Debug core, while relocation triggers one full comparison. Entry-only installed-pack planning reduced the observed planning slice from `48.0 ms` to `1.17 ms`; table-driven, format-compatible CRC32 reduced dependency-image deserialization from `16.1 ms` to `3.23 ms`. An isolated Debug 54-dependency sample completed semantic analysis in `49.6 ms`, entry materialization in `10.2 ms`, and reached the listener in `106.7 ms`; warm image loading was `3.39 ms` and listener readiness `21.2 ms`. After isolating `test-vm` from the production artifact root, a two-round controlled diagnostic measured Node readiness at `61.5/58.1 ms`, VJ source at `109.4/110.6 ms`, and the same VJ native binary at `1046.6/84.7 ms` while its internal listener trace remained `3.18/2.20 ms`. The raw native lane's corresponding `524.0/55.0 ms` split identifies a first-use macOS artifact/file/signature/page-cache component outside the runtime trace. A new ReleaseFast single-file server embeds the network backend in the application runtime and bypasses first-listen `dlopen`; a five-round real linked VJBlog probe reached listener readiness in `18.5–21.6 ms`, with artifact load `~4.9 ms` and module load `~3.7 ms` in every round, while `/health` returned 200. These are diagnostic samples rather than randomized Node/VJ comparison rounds. Pre-main attribution, semantic snapshot hydration, and repeated controlled rounds remain open | [ ] |
| VJ-ENG-M03 | Build/run separation | `vj build` produces a runnable application artifact; `vj run` remains an explicit development path | Native artifact smoke test from a clean directory | [x] |
| VJ-ENG-M04 | Native artifact startup | VJBlog API starts without parsing or compiling its VJ source at process startup | Time-to-listen gate on the correctness-first npm artifact | [x] |
| VJ-ENG-M05 | Bytecode artifact startup | A portable precompiled VJ bytecode/application bundle can start without rebuilding the module graph or skipping dependency initialization | Cache ABI 22 loads an authenticated application entry image plus the installed 54-dependency aggregate directly. Project-local dependencies remain separate executable images, are ordered from the complete import and re-export graph, and initialize after the installed aggregate but before the explicitly selected entry. The 2026-08-28 re-export reproduction proved both cold materialization and a subsequent cache hit. Cold/warm trace gates reject linker phases; complete-install relocation and real listener execution pass | [x] |
| VJ-ENG-M06 | Cache identity | Unchanged toolchain and source do not invalidate application artifacts because of incidental file timestamps | Cache ABI 22 binds logical module source/compiler-core/export-API/dependency-API/bytecode content plus the entry/dependency image layout. The 2026-08-28 stale-reexport reproduction proved that selecting only the adjacent core library did not bind CLI-owned codegen/runtime changes. Compiler identity and content fingerprint now compose both the launcher and adjacent project-owned core library; a change to either invalidates cached bytecode. Unchanged installations use exact composite file identity while relocation performs content authentication. Split images retain exact dependency source identities, and the cache gates cover relocation, corruption, changed source/compiler, and warm dependency-image invalidation | [x] |
| VJ-ENG-M07 | Compiler daemon | Development mode reuses a persistent compiler/module service instead of starting a full compiler pipeline per process | Real VJBlog repeated-start/recovery gate plus Stage12.2 edit/reload benchmark; 2026-08-31 rerun observed service PID and linked-artifact reuse across the second API+React launch, unchanged artifact identity, stale-identity replacement, and recovery after owned service termination; the edit/reload run measured initial `0.542s`, leaf `0.333s`, clean `0.000s`, and restart `0.197s`, proving context reuse on one service. The contract also records owner `quit`/EOF shutdown, binary/backend identity replacement, exact source-root mismatch replacement that terminates the stale same-binary service, dedicated startup split with daemon `2.936s`, prewarmed VM backend/frontend `3.853/4.193s`, native artifact backend/frontend `1.262/1.592s`, native startup service-free, and ten unchanged launches retaining one PID and artifact identity; cancellation closure remains open | [x] |
| VJ-ENG-M08 | VM execution tiers | VJ has a measured baseline interpreter and a production tiering strategy for hot functions | NDVJ-10 validates bytecode CFG/stack merges and emits W^X arm64/x86_64 code without LLVM. Constants, locals, return, guarded integer addition/subtraction/comparisons, branches, backedges, exact bytecode-PC checkpoints, resumable guard deoptimization, indexed `BC_CALL_W`, guarded dynamic tier-to-tier `BC_CALL`, a narrow synchronous-native fast call, GC-rooted shared string constants, canonical ordinary-function bridging, guarded integer-leaf inlining, and binding-guarded native-wrapper forwarding are implemented. Untiered closures and await-capable task activations deopt before the call; tests prove no duplicate native side effects. The final combined VM slice passes `132/132` in macOS Debug, macOS ReleaseFast, and Linux x86_64 ReleaseFast. The post-checkpoint 15-pair leaf result remains `731.108 ms` interpreter versus `536.520 ms` baseline (`1.382x` paired median). Eliminating `S_NEW` as a rejection reason did not establish an Express throughput gain. A sustained real-listener sample captured 3,631 of 3,723 main-thread samples under `vj_vm_invoke_native_tier_impl`, with the dominant stack recursively crossing baseline call helpers back into `vj_interpret`. Cumulative telemetry later refined that diagnosis: real VJBlog had little sustained deoptimization but many baseline child activations, and guarded native forwarding removed about `70.7%` of sampled child executions in the focused trace. Continuous general managed-value regions, exception/debugger/profiler parity, Linux listener evidence, and a stable cross-runtime product win remain open | [ ] |
| VJ-ENG-M09 | Native/JIT code quality | Hot VJ functions can reach a real in-process native tier without making cold startup worse | `test_native_pipeline_executes_in_process_jit_entry` and `native_pipeline_promotes_retained_ir_function` prove explicit native execution and retained-IR promotion. `make check-vj-native-tier-promotion` observes the scalar `hotValue` fixture scheduled and promoted at exactly 1,000 calls, plus `managedValue` rejected at the same threshold with `managed_return_type`; a focused sample compiled in `9.118 ms` and recorded about `552,387 calls/s` over the steady 100,000-call sample. This does not prove product-tier coverage. The latest valid c16/3000 three-round shape measured Node Express at `37,803.2 req/s`, VJ source Express at `17,240.3 req/s`, and VJ native Express at `51,836.2 req/s`. The remaining source gap is about `2.19x`, not the older approximately eightfold result. Shared receiver-shape and call-target feedback now drive exact function/closure identity guards; ordinary `FUNCTION` values reuse canonical module closures without caller deopt. Cumulative tier telemetry showed that real VJBlog had little sustained deoptimization but 96,615 sampled child executions. A symbolic, binding-guarded native-forwarding plan now removes exact parameter-preserving VJ wrappers without function-name special cases. Mechanism tracing recorded 60,509 forwarded calls and only 28,309 child executions. A trace-free nine-pair VJBlog A/B reported `1.1442x` median throughput and `0.8197` median p95 ratio, the first repeatable product-level benefit from closing machine-code islands. Per-callsite telemetry then exposed a separate tier-controller defect: the native-entry ABI's six-argument limit suppressed baseline hotness for wide VJ functions. The fixed real listener changed `dispatchMatchedRouteCore` from no tier events and `64/0` misses/hits to 32 sampled executions with no deopt and `17/47` misses/hits. Its trace-free nine-pair throughput ratio was only `0.9899x` (`0.9999x` warm-only), so no product-performance credit is assigned. Canonical closure metadata/environment separation, all three capture modes, baseline-frame capture closing, and stack-relocation safety now pass `135/135` in macOS Debug and ReleaseFast. Experimental closure tiering compiles the two Express middleware-chain functions and the captured lambda with zero deoptimizations, but its combined nine-pair throughput ratio is `0.9331x`; it remains opt-in and receives no product credit. This exposes the next architecture owner: tier profitability and direct machine-code call/managed-value fast paths. Installed mid-tier code, randomized Node control, Linux VM rerun, and Linux real-listener acceptance remain open | [ ] |
| VJ-ENG-M10 | Runtime memory | Startup and steady-state memory are measured and bounded against Node baseline | `VJ_VM_STATS_FILE` now records and gates positive `process_rss_bytes`, alongside heap/allocation/GC fields; the native-tier cold/hot benchmark captures these resources per fixture and exposes the native RSS cost. Public allocation observation now remains balanced across VM-owned heaps, no-current-VM inspection, auxiliary buffers, and concurrent teardown (`test-cpp20-runtime`: `7658/7658`). Fixed-workload Node comparison, pause/memory budgets, and true steady-state sampling remain required | [ ] |
| VJ-ENG-M11 | HTTP event engine | libhv-backed `std.net` has event-loop, keep-alive, concurrency, body, and response behavior benchmarked against Node HTTP | Native sampling found repeated full request-header materialization on ingress; transport header names are normalized at the boundary and `createRequest` now uses a lowercase-only accessor while public manual-object lookup retains its fallback. Direct native calls now skip argument-root scopes for statically primitive/string-only calls while retaining them for aggregate-capable arguments; the common two-argument route callback uses fixed-arity `_call_fn2` instead of the variadic boundary. Eligible literal, body-field, and one terminal-parameter ordinary handlers now lower to frame/sink sidecars with real-listener parity and a checked aggregate fallback. Frame body-field and tail-parameter candidates now preserve validated response status metadata, route planning no longer hides a later exact route behind an unrelated earlier tail pattern, and the matched tail route parameter is now published as a named borrowed frame slot for `getParam` lowering. The c16/200 profile is decisive: public aggregate dispatch averaged `0.512 ms` with 8,328 boxed values over 201 requests, while the shared-listener frame/sink lane averaged `0.002 ms` with 22 boxed values. The current 2026-09-06 real VJBlog native artifact records `/health` and `/api/posts` as `frame=1`, with `201` borrowed-frame entries, zero HTTP managed materializations, zero managed handler calls, zero deoptimizations, and `201` owned body writes in the c16/200 sample. The owned response path keeps the serialized head and body as separate connection-owned strings and submits two libuv buffers, while the borrowed reply API remains unchanged. The compiler-registered AOT call-target guard now uses exact target identity when internal macOS symbols are unavailable. This closes one entry/guard and response-body ownership boundary but not the complete managed handler/value region. Request-local allocation regions and a Node-style owner-loop/worker topology remain open | [ ] |
| VJ-ENG-M12 | HTTP performance | VJ HTTP p95/p99 latency and throughput meet or exceed the Node baseline for the reference workloads | The latest valid c16/3000 three-round shape measured Node Express at `37,803.2 req/s`, VJ source Express at `17,240.3 req/s`, VJ native Express at `51,836.2 req/s`, Node raw at `53,827.2 req/s`, and VJ raw at `60,654.0 req/s`. This rules out listener/transport throughput as the primary blocker and isolates an approximately `2.19x` source-execution gap. The older c16/4200 result remains historical evidence, not the current baseline. Receiver-shape and dynamic call-target feedback reach guarded mid-tier graph nodes, and one capture-free integer-leaf dynamic-call shape now reaches guarded executable inlining. Continuous optimized handler regions, general managed-value/call specialization, repeated middleware/JSON workloads, randomized cold/warm/steady-state rounds, and release-hardware stability remain open | [ ] |
| VJ-ENG-M13 | Router engine | Router matching is indexed/specialized and avoids unnecessary dynamic dispatch on hot paths | Route matrix, profile, and latency gate | [ ] |
| VJ-ENG-M14 | Middleware engine | Middleware chains have predictable allocation and call overhead | Middleware microbenchmarks and API workload proof | [ ] |
| VJ-ENG-M15 | JSON/body path | JSON, multipart, headers, and response serialization have native fast paths with security parity | Inbound HTTP headers are normalized at the transport boundary; native JSON string getters avoid temporary child wrappers, and `createRequest` avoids materializing all header keys for transport events. `objectKeyCount` avoids temporary key arrays for empty response headers. Native call lowering avoids root-scope allocation for primitive/string-only arguments, preserving aggregate rooting for `Any`/array/struct values. JSON wrappers without VJ-side dynamic fields now serialize their owned yyjson tree directly; dynamic-field wrappers retain clone-and-merge semantics. The typed `frame_json_plan` response path now writes validated string, integer, boolean, and nested static-object fields directly with JSON escaping where applicable instead of building a per-request yyjson mutable output document, with real-listener coverage for ordinary, quote-containing body values, scalar JSON values, and the common `sendJson(res, { ... })` source form. Body-field and tail-parameter string response helpers now use the same native JSON string writer without a per-value mutable document; input body parsing remains yyjson-backed. Query-parameter fields from `getQuery(req, "name")` now use the frame query slice, last-value-wins repeated-key semantics, and percent/plus decoding before JSON escaping; the real listener gate covers repeated and encoded values. The direct JSON field path now transfers its completed body string through an owned response sink and submits the serialized head/body as two libuv buffers, removing the prior body append into one contiguous wire buffer. The c16/200 real VJBlog sample recorded `201` owned body writes, `100` response-writer reservations, `0` capacity growths, and `0` conversion calls while validating `200/200` response bodies. The writer temporary string remains, and the complete database-to-handler-to-JSON continuity, multipart coverage, transport/source comparison, and full security-parity benchmarking remain open | [ ] |
| VJ-ENG-M16 | Express product surface | VJ Express covers the maintained Express-style application contract without compatibility shims | API contract, examples, and conformance suite | [ ] |
| VJ-ENG-M17 | VJBlog fast path | `make vjblog-dev-full` does not rebuild native artifacts by default when a valid artifact exists; fast API and React startup are explicit | `check_vjblog_fast_launcher.py` warm API/React readiness gate | [x] |
| VJ-ENG-M18 | Production release path | npm/release bundle contains a prebuilt or build-once API startup path with documented platform limits | Clean install and real listener gate | [ ] |
| VJ-ENG-M19 | Observability | Users can see which phase is slow without debug logging or guesswork | Stable startup telemetry contract | [ ] |
| VJ-ENG-M20 | Competitiveness closure | VJ wins the declared startup and HTTP workloads without regressions in correctness or security | Final cross-runtime report and GA gate | [ ] |
| VJ-ENG-M21 | Async/event-loop contract | VJ has explicit event-loop scheduling, non-blocking I/O, fairness, cancellation, timeout, and backpressure semantics | Event-loop lag, starvation, abort, and overload tests | [ ] |
| VJ-ENG-M22 | Worker pool and CPU isolation | Expensive or blocking work can be isolated from request scheduling with a measured worker-pool contract | CPU-bound versus I/O-bound benchmark and saturation test | [ ] |
| VJ-ENG-M23 | Multi-core scaling | VJ has a documented process/worker scaling model and proves graceful startup, readiness, shutdown, and load distribution | Multi-core scaling report with failure and shutdown evidence | [ ] |
| VJ-ENG-M24 | HTTP streaming and backpressure | Request/response streaming, chunked transfer, keep-alive, abort, timeout, size limits, and write backpressure are correct and bounded | Protocol conformance plus slow-client/slow-consumer tests | [ ] |
| VJ-ENG-M25 | Snapshot and embedded artifact | VJ can load an explicitly defined embedded/precompiled application artifact and, if supported, serialized startup state with safe target invalidation | Clean-machine artifact and same-target cold-start report | [ ] |
| VJ-ENG-M26 | Runtime diagnostics | CPU profile, allocation/GC, event-loop lag, startup phases, and request timing can be collected without changing workload semantics | Repeatable diagnostic artifact and overhead budget | [ ] |
| VJ-ENG-M27 | Express ecosystem boundary | VJ Express compatibility is stated per maintained API and middleware class; unsupported Node behavior is explicit rather than implied | Conformance catalog, negative tests, and compatibility report | [ ] |

## 4. Competitive definition

“Surpass Node.js” must be reported per workload, not as an unqualified slogan.
The release target is:

- packaged VJ application time-to-listen is no slower than the Node baseline
  and has a separately recorded stretch target to beat it by 2x;
- VJ API p95 and p99 latency are no worse than the Node baseline on the same
  workload;
- at least one declared workload has VJ throughput at least 1.25x the Node
  baseline, with no correctness, security, or memory-budget regression;
- the declared workload set includes I/O-bound, CPU-bound, streaming, error,
  and concurrent/multi-core cases rather than a single hello-world endpoint;
- development cold-start, warm-start, and source-edit reload are reported
  separately from packaged production startup.

If a target is not measured on both runtimes, it remains open rather than being
described as achieved.

P4-03 JSON terminal evidence on 2026-09-05: supported deferred aggregate
wrapper fields now use one-target direct construction for scalar fields and
array/object elements, removing the parent-tree clone from the typed-row
terminal boundary. The focused VM and O2 native fixture passed with 79-byte
wire equality, `direct_value_builds=1`, and `conversion_calls=0`; the
ReleaseFast native runtime suite passed `345/345`. The rebuilt native VJBlog
artifact served 8/8 populated HTTP 200 responses with zero managed HTTP
materializations, zero pending write polls, and clean shutdown; its JSON
profile recorded `direct_value_builds=3` and `conversion_calls=4`. This is
bounded evidence for M15/P4-03 only, not a Node comparison, throughput credit,
Linux result, or P4-03 completion. See
[`evidence/vj-native-json-direct-value-build-2026-09-05.json`](evidence/vj-native-json-direct-value-build-2026-09-05.json).

Nested JSON terminal evidence on 2026-09-05: supported deferred object values
now recurse through the same target-document builder instead of forcing the
whole response through generic conversion. The focused VM/O2 native fixture
passed with 102-byte wire equality and zero conversion calls. Real VJBlog
detail traffic then validated 12,000/12,000 bodies with
`direct_value_builds=12001`, `conversion_calls=0`, zero managed HTTP
materializations, and clean shutdown; the three-route `c1/c4/c16/c64` matrix
validated 1,120/1,120 bodies. This is bounded M15/P4-03 evidence only and does
not close P4-03, Node comparison, Linux, or throughput gates. See
[`evidence/vj-native-json-nested-deferred-object-2026-09-05.json`](evidence/vj-native-json-nested-deferred-object-2026-09-05.json).

Boxed-object-array terminal evidence on 2026-09-05: ordinary boxed VJ objects
inside boxed `[object]` arrays and `type_id=0` dynamic rows now recurse through
the direct terminal serializer. The focused VM/O2 native fixture passed with
134-byte wire equality and zero conversion calls. The public eleven-route
read profile recorded zero JSON conversion calls, zero managed HTTP
materializations, and zero pending write polls. Populated VJBlog detail
traffic validated 12,000/12,000 bodies with `direct_value_builds=12001` and
`conversion_calls=0`; the populated `c1/c4/c16/c64` matrix validated 560/560
bodies with no forced shutdown. This is bounded M15/P4-03 evidence only and
does not close P4-03, Node comparison, Linux, or throughput gates. See
[`evidence/vj-native-json-boxed-object-array-2026-09-05.json`](evidence/vj-native-json-boxed-object-array-2026-09-05.json).

Response-writer reservation evidence on 2026-09-06: the direct terminal now
measures proven response fields before writing and reserves the complete
escaped body capacity for homogeneous raw-string typed database-row arrays.
The focused fixture passed with exact JSON, one reservation, and zero
post-reservation capacity growths; the generic-array control retained zero
reservations and the existing fallback serializer. A populated native VJBlog
`/api/posts` run validated `200/200` bodies at concurrency 16 and recorded 200
reservations, zero post-reservation growths, zero compact-array promotions,
zero JSON conversions, and graceful shutdown. This is bounded M15/P4-03
evidence only: the temporary writer string, request-owned typed array and
sidecars, transport copy, continuous optimized handler region, Node comparison,
Linux evidence, startup-image or snapshot proof, throughput credit, and P4-03
completion remain open. See
[`evidence/vj-native-json-writer-reservation-2026-09-06.json`](evidence/vj-native-json-writer-reservation-2026-09-06.json).

Database-row ownership-sidecar evidence on 2026-09-06: validated raw typed
database rows no longer reserve or resize the unused managed ownership vector;
generic typed-field paths retain their ownership storage and promotion rules.
The focused fixture passed with one ownership elision, one raw-sidecar reserve,
zero sidecar growths, and successful explicit materialization. A rebuilt native
VJBlog `/api/posts` run validated `200/200` bodies at concurrency 16 and
recorded 400 row-level ownership elisions, zero compact promotions, zero JSON
conversions, zero managed materializations, and graceful shutdown. This is
bounded M15/P4-03 evidence only: the request-owned typed array and raw sidecars,
temporary writer buffer, transport copy, continuous optimized handler region,
Node comparison, Linux evidence, startup-image or snapshot proof, throughput
credit, and P4-03 completion remain open. See
[`evidence/vj-native-db-row-ownership-elision-2026-09-06.json`](evidence/vj-native-db-row-ownership-elision-2026-09-06.json).

Database-row field-slot evidence on 2026-09-06: compact raw typed database
rows no longer append null `typed_fields` placeholders; promotion restores
those slots before generic access, and promoted rows retain aligned offsets.
The focused fixture passed with one field-slot elision, one ownership elision,
successful raw JSON, and successful explicit promotion/materialization. A
rebuilt native VJBlog `/api/posts` run validated `200/200` bodies at concurrency
16 and recorded 400 field-slot elisions, 400 ownership elisions, zero compact
promotions, zero JSON conversions, zero managed materializations, and graceful
shutdown. This is bounded M15/P4-03 evidence only: the request-owned typed
array, row descriptors and raw sidecars, promotion allocation, temporary writer
buffer, transport copy, continuous optimized handler region, Node comparison,
Linux evidence, startup-image or snapshot proof, throughput credit, and P4-03
completion remain open. See
[`evidence/vj-native-db-row-field-slot-elision-2026-09-06.json`](evidence/vj-native-db-row-field-slot-elision-2026-09-06.json).

Database-row descriptor evidence on 2026-09-06: compact homogeneous typed
database arrays now retain only explicit capacity and validated layout metadata;
raw JSON terminal paths derive row descriptors from the stable layout, while
promotion synthesizes descriptors before generic or mixed access. Focused
native runtime passed `357/357`; C++20 runtime passed `10774/10774` in Debug
and `10277/10277` in ReleaseFast; JSON passed `28/28`; the ReleaseFast build,
compiler-free startup gate, route-boundary gate, and quick lint passed. A
rebuilt native VJBlog `/api/posts` run validated `200/200` bodies at
concurrency 16 and recorded 400 row-descriptor elisions, 400 field-slot
elisions, 400 ownership elisions, zero compact promotions, zero JSON
conversions, zero managed materializations, zero response-writer growths, and
graceful shutdown. The async native-tier worker now holds IR references until
join, preserving the tier-up validation lifetime. This is bounded M15/P4-03
evidence only: the request-owned typed array and sidecars, promotion
allocation, temporary writer buffer, transport copy, continuous optimized
handler region, Node comparison, Linux evidence, startup-image or snapshot
proof, throughput credit, and P4-03 completion remain open. See
[`evidence/vj-native-db-row-descriptor-elision-2026-09-06.json`](evidence/vj-native-db-row-descriptor-elision-2026-09-06.json).

Native JSON response all-terminal scope evidence on 2026-09-06: the owning
LLVM cleanup now accepts optimized handler entry blocks that retain legal array
setup or PHI instructions before `request_active`, while requiring that guard
to remain the final non-terminator before the scope branch. The module scan
also covers plain, status, API-header, and API-header-plus-status fused JSON
writers. The optimized `handlePostsList` body now retains only its two query
scope pairs and zero response scope pairs across the successful five-field
terminal and the three status-error terminals. The response-field lowering
gate, full Debug and ReleaseFast runtime suites, real native `/api/posts`
artifact run, startup gate, and route-boundary gate passed. Evidence is
recorded in
[`evidence/vj-native-json-response-all-scope-elision-2026-09-06.json`](evidence/vj-native-json-response-all-scope-elision-2026-09-06.json).

This is bounded P4-03 evidence only. Dynamic, managed, asynchronous, and
non-empty aggregate scopes remain on their existing paths; the complete
database-to-handler-to-JSON continuous region, general guards, invalidation,
Node comparison, Linux evidence, startup-image or snapshot proof, throughput
credit, and P4-03 completion remain open. Do not advance to P4-04 OSR work.

Typed database-row direct-handle evidence on 2026-09-06: the proven compact
database-row producer now uses a direct raw-handle append ABI that skips the
generic request/process handle-registry lookup. The compiler emits that symbol
only for the verified same-identity compact allocation chain; VM, generic, and
unproven native arrays retain the registry-validated ABI. The focused runtime
negative control rejected generic storage, while the rebuilt VJBlog O2 gate
observed the direct symbol and no old symbol. A fresh `/api/posts` native run
validated `200/200` bodies at concurrency 16 and recorded 400 direct typed-row
handle fast paths, zero compact promotions, zero JSON conversions, zero managed
HTTP materializations, and graceful shutdown. This is bounded P4-03/M15
evidence only: it does not establish a throughput credit, Node comparison,
Linux result, startup-image or snapshot completion, or P4-03 completion. See
[`evidence/vj-native-db-typed-row-direct-handle-2026-09-06.json`](evidence/vj-native-db-typed-row-direct-handle-2026-09-06.json).

Native JSON response direct-handle evidence on 2026-09-06: the successful
`handlePostsList` response now emits the compiler-proven `direct_typed_array`
kind for its compact typed database-array field. The initial lowering and the
post-optimization LLVM fusion pass both preserve the allocation-to-direct-push
identity through loop PHIs. The runtime validates the raw pointer and compact
storage mode, then streams the typed array without the generic handle-registry
lookup; ordinary response arrays keep the registry-backed kind. Focused native
runtime passed `1/1`, the full native runtime string suite passed `357/357`,
C++20 runtime passed `10664/10664`, and JSON passed `28/28`. The rebuilt O2
gate observed exactly one direct response kind and no regression in the fused
response-field contract. A fresh native VJBlog `/api/posts` run validated
`200/200` bodies at concurrency 16 and recorded 200 direct response-array
handle fast paths, zero generic response-array handle fast paths, 400 direct
typed-row handle fast paths, zero compact promotions, zero JSON conversions,
zero response-writer growths, and graceful shutdown. This is bounded P4-03/M15
evidence only: it does not establish a throughput credit, Node comparison,
Linux result, startup-image or snapshot completion, or P4-03 completion. See
[`evidence/vj-native-json-response-direct-handle-2026-09-06.json`](evidence/vj-native-json-response-direct-handle-2026-09-06.json).

Native typed health-status evidence on 2026-09-06: `healthWithConfig` now
keeps app and database probe facts typed through status consumption. The
database aggregate is lowered natively and its scalar fields are passed to
the dynamic JSON projector, avoiding an exported aggregate reboxing boundary.
The focused lowering gate passed with direct `extractvalue` reads, exactly
two direct status comparisons, no generic JSON getter, and no aggregate
status re-read. API HTTP, compiler-free startup, route-boundary,
authentication, runtime, JSON, and quality checks passed. The real cold
`/health` artifact run validated `200/200` responses at concurrency 16 and
shut down gracefully; observed throughput was `18359.9936` requests per
second with p50 `0.642292 ms` and p95 `2.753792 ms`. This is not a Node
comparison or a performance credit. See
[`evidence/vj-native-health-typed-status-2026-09-06.json`](evidence/vj-native-health-typed-status-2026-09-06.json).

This evidence closes only the bounded health-status read observation. App and
config reads, dynamic JSON publication, deferred streaming, writer and
transport boundaries, remaining managed values, Linux evidence, startup
image or snapshot completion, and P4-03 completion remain open.

Native fixed health-configuration ABI evidence on 2026-09-06:
`healthConfigForRuntime` publishes a seven-string native aggregate from scalar
cache slots, and the real `healthWithConfig` helper accepts that aggregate
with direct `extractvalue` configuration reads. The complete `BlogConfig`
cache remains available to other handlers. The focused LLVM gate, VM
preparation contract, public API HTTP, compiler-free startup, route-boundary,
authentication, ReleaseFast runtime, JSON, and quality checks passed. A cold
native `/health` run validated `200/200` responses at concurrency 16 and
graceful shutdown; observed throughput was `17104.4932` requests per second
with p50 `0.663792 ms` and p95 `2.90125 ms`. This is not a Node comparison or
a performance credit. See
[`evidence/vj-native-health-config-fixed-abi-2026-09-06.json`](evidence/vj-native-health-config-fixed-abi-2026-09-06.json).

This evidence closes only the fixed health-configuration call boundary.
Dynamic JSON publication, deferred streaming, writer and transport
boundaries, remaining managed values, Linux evidence, startup image or
snapshot completion, and P4-03 completion remain open.

Native health object-response-field evidence on 2026-09-06: the direct JSON
response-field ABI now accepts a compiler-proven static-object value as a
bounded nested field. LLVM emits object kind `5` for the `app` and `database`
fields in the real health handler and retains the direct
`vj_rt_http_response_frame_send_json_fields` terminal. The enclosing managed
response builder is absent, while unproven object values retain the fallback.
The focused nested-object runtime test, health lowering gate, VM preparation
contract, ReleaseFast native runtime (`357/357`), C++20 runtime (`10130/10130`),
JSON (`28/28`), API build, HTTP contract, compiler-free startup,
route-boundary, authentication, and quick-lint checks passed. A fresh cold
native `/health` artifact validated `200/200` bodies at concurrency 16,
reached readiness in `106.948583 ms`, observed `14956.9983 req/s`, and shut
down gracefully. The direct callback path does not currently register the
JSON profile reporter, so no product-level zero-conversion claim is recorded.
See [`evidence/vj-native-health-object-response-field-2026-09-06.json`](evidence/vj-native-health-object-response-field-2026-09-06.json).

This is bounded P4-03/M15 evidence only. Nested managed wrappers, request-owned
fields, the final writer buffer, transport copy, remaining managed values,
general guards, invalidation, the existing `/combined/:id` route-parameter
shape-plan failure, Node comparison, Linux evidence, startup-image or
snapshot proof, throughput credit, and P4-03 completion remain open. Do not
advance to P4-04 OSR work.

Native route-frame promotion correction on 2026-09-06: the existing native JSON
shape-plan failure was traced to `native_http_promote_frame_context`, which
rebuilds a heap frame and clears route-derived parameter state after a failed
native call-target guard. The deoptimization path now repopulates route
parameters from the selected route before lazy managed `Request` materialization.
The real shape-plan executable passed: `/combined/42` and `/tail-created/42`
both returned the expected `id` value, while the mismatched-route negative
control remained valid. ReleaseFast native runtime passed `357/357`, C++20
runtime passed `10064/10064`, JSON passed `28/28`, and the real VJBlog route
boundary and HTTP API checks passed. See
[`evidence/vj-native-route-frame-promotion-2026-09-06.json`](evidence/vj-native-route-frame-promotion-2026-09-06.json).

This is bounded P4-03 deoptimization-state evidence only. It does not establish
universal frame-sidecar entry, complete managed-value elimination, general
guard invalidation, Node comparison, Linux evidence, startup-image or snapshot
completion, throughput credit, or P4-03 completion. Do not advance to P4-04
OSR work.

Native call-target identity correction on 2026-09-06: compiler-registered AOT
sidecars previously failed their request-time guard on macOS because the
runtime tried to rediscover an exact dynamic symbol for an internal generated
function. The guard now compares the current first-class function payload with
the compiler-authenticated ordinary registration target for sidecar routes;
unregistered ordinary handlers retain full ABI signature validation. The real
shape-plan gate now records successful frame-handler execution for both
parameterized routes and no managed reconstruction. Native runtime passed
`357/357`, C++20 runtime passed `10070/10070`, JSON passed `28/28`, and the
real VJBlog route-boundary and HTTP API checks passed. A fresh native VJBlog
artifact then validated `200/200` `/health` and `/api/posts` bodies at
concurrency 16, recorded `201` borrowed-frame entries, zero managed
materializations, zero managed handler calls, zero deoptimizations, and exited
gracefully. See
[`evidence/vj-native-call-target-identity-2026-09-06.json`](evidence/vj-native-call-target-identity-2026-09-06.json).

This is bounded P4-03 call-target guard evidence only. Mutable route-plan
replacement invalidation, remaining managed Request/Response/JSON values,
complete database-to-handler-to-JSON continuity, Node comparison, Linux
evidence, startup-image or snapshot completion, throughput credit, and P4-03
completion remain open. Do not advance to P4-04 OSR work.


P4-03 request-scope correctness evidence on 2026-09-06: successful direct
array consumption now rebases descendant scope boundaries after removing an
ancestor allocation. A failing three-scope regression now proves timely inner
cleanup and exactly-once consumption through duplicate nested descriptors.
Response tests passed 9/9, native runtime 365/365, C++20 runtime 10075/10075,
JSON 28/28, and four selected native pipeline cases passed. The new source
fixture and dynamic-array control passed separate VM execution. A rebuilt
native VJBlog artifact validated 200/200 detail responses at c16 with graceful
shutdown. This bounds the scope-correctness claim; continuous regions,
allocation boundaries, Node comparison, Linux, and P4-03 remain open. See
[`evidence/vj-native-direct-array-nested-scope-2026-09-06.json`](evidence/vj-native-direct-array-nested-scope-2026-09-06.json).

## 5. Non-negotiable architecture decisions

- `vj run` is a development execution path, not the only application runtime.
- Production VJ applications must load a precompiled native or bytecode
  artifact; they must not compile the full source graph on every start.
- Compiler caches must be content/toolchain based and portable by contract;
  incidental timestamps may not cause avoidable full rebuilds.
- Native HTTP transport and VJ-level routing must be benchmarked separately so
  framework overhead cannot be hidden inside transport claims.
- Event-loop scheduling, worker-pool isolation, backpressure, cancellation,
  and multi-core scaling are first-class contracts, not inferred from a
  throughput number.
- VJ must distinguish ordinary source startup from optional snapshot/embedded
  artifact startup; each artifact mode has an explicit target and invalidation
  contract.
- All optimizations require VM/native parity, security regression coverage, and
  a reproducible benchmark artifact.
