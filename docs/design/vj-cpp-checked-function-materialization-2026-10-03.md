# Checked Function Ownership and Executable Materialization

Status: the checked-function catalog and deferred CFG remain proposals. Demand-owned immutable GC metadata is implemented in C++ and has passed correctness and retained typed-slot comparisons; final five-product Node qualification passes the initial 2x gate on public-read and category-edit only. Operation ABI 2 is unchanged.

## Confirmed work and demand

The ordinary source entry completes all transitive static checks before calling `vj_cpp_product_run`. It directly constructs checked CFG; the historical generic-IR pipeline is absent. Three fully captured typed-slot runs prepare 455 functions, including copy/validation and GC root-map analysis. Three additional real public-read acquisitions each enter 135 distinct functions across startup, readiness, warmup, 10,000 validated requests and graceful shutdown. The remaining 320 have zero entry counts in that complete sampled run.

The census includes every prepared function and validates IDs 0 through 454, nonnegative integer counters, and absence of native/compiled continuation execution. It establishes observed demand, not startup-only reachability or proof that functions can be removed. Source, product and installed-resource identities are unchanged across acquisition. These instrumented 30,000 demand responses are separate from comparative scores and from the preceding 30,000 startup diagnostic responses.

Historical typed-slot diagnostic ranges are approximately 6.1–6.3 ms for CFG construction and 3.9–4.1 ms for typed program setup. Preparation includes 1.37–1.44 ms of copy/validation and 2.07–2.25 ms of root analysis. Their nested scopes are not additive. The 320/455 function count must not be converted into an expected percentage or milliseconds saved; per-function costs are not measured.

## Mature mechanisms and VJ boundary

[V8 separates preparsing from executable compilation](https://v8.dev/blog/preparser), admitting eagerly needed functions and delaying other executable bodies. Its JavaScript checking contract differs from VJ's complete static checking. Borrow executable demand as a compilation boundary, while retaining VJ's complete checking requirement.

[Go separates syntax, type checking and executable IR construction](https://go.dev/src/cmd/compile/README). Its [canonical UIR writer and type-only readers](https://go.dev/src/cmd/compile/internal/noder/README) illustrate that declaration/type information and executable bodies can have distinct consumers. Adopting Go's complete ahead-of-time build policy would not itself remove cold source compilation from `vj run`.

The selected investigation is one immutable checked-function catalog with separate executable materialization. Whole-program reachability includes callbacks stored in routes; it does not prove they execute during startup. Keep all checked declarations, signatures and closure identities. Materialize executable CFG and root maps when their execution owner requires them.

## Ownership and invariants

### First graph ownership replacement: implementation contract

The first C++ component is implemented as an immutable admitted compilation graph.
Its current qualification is described in the [canonical source-owner result record](vj-cpp-canonical-source-five-policy-results-2026-10-03.md). Admission
consumes only the semantic checker's source-ordered `CheckedModuleEdge`
records after complete checking, including named, export-all and namespace
re-export declarations. Declaration collection resolves re-export dependencies
before publishing a complete source owner. One canonical analyzer identity receives one
module ID. The graph owns its node/edge tables and initialization order, while
borrowing source analyzers and module arenas only during executable lowering.
The CLI compilation owner must outlive that lowering; published executable
programs retain no graph or source pointers.

Semantic checking also publishes the validated export surface for entries and
imports. Local export conflicts, missing names and re-export conflicts fail before
publication. Loader finalization transfers the same export table; it does not
rebind the source's exports. Export construction checks allocation/insertion
results and constructs contiguous symbol arrays after local export collection
and after re-export resolution. It sorts each array with
`std::sort`. The previous duplicate array reconstruction and insertion sort are
removed. Source arenas own descriptors; the analyzer owns the export hash table
until transfer, after which the module owns it. Reset/destruction release only
an untransferred table. CLI registration receives the actual checked analyzer,
validates its AST and symbol table, and transfers that same surface. Re-registering
a finalized entry with the same AST, symbol table and analyzer preserves its ready
state and table. A mismatched owner is rejected before cached or CLI identity changes. Runtime graph tables are retired immediately after
owned executable lowering.

Admission validates checked-program identity, complete nondeferred checking,
canonical module readiness, edge/declaration correspondence, duplicate module
identity and cycles. It publishes only after successful validation. Allocation
failure leaves no published graph. Its iterative dependency-first walk avoids
source recursion. Initialization order follows checked imports in source order,
including shared dependencies exactly once. This component does not reinterpret
import spellings, enumerate the module cache, resolve namespace paths or infer
additional dependencies from exported symbol tables.

Executable lowering accepts that admitted graph. Delete its old namespace,
cache-view and module-dependency graph reconstruction. Function/value references
must still have definition owners in the admitted graph, and executable
capability checks still finish before effects. The existing source loader and
per-module type contexts are not replaced by this component; it is not the full
canonical compilation session or deferred CFG design.

Acceptance includes named and namespace imports, callback bindings, shared
imports, source-order initialization, complete uncalled-body rejection, missing
or forged checked edges, cycles and unavailable source owners. Run ordinary
source gates and equivalent five-policy retained/current/Node acquisitions.
The previous module-discovery child is approximately 0.5 ms: no larger startup
benefit is predicted from this component alone. This establishes the checked
graph boundary required before replacing the upstream loader/type owner.

### Further retained-product attribution

Three retained SQL-owner ordinary-path detailed captures validate 30,000 nineteen-route responses.
Each has 53 distinct dependency parse observations and 697 distinct timed
path/declaration pairs, including entry and intrinsic declarations. Dependency
parser scopes total 4.082–4.230 ms; declaration type-check scopes total
2.502–2.772 ms, excluding semantic-level validation outside those timers.
Async checking is 0.145–0.190 ms and effect propagation 0.406–0.429 ms.
These are nested diagnostic scopes, with synchronous detail-output overhead;
the larger parent times cannot establish a regression or gain. No single
measured declaration dominates these costs, and these sites show no duplicate
parse or declaration observation. Internal helper repetition remains unproven.

For that historical acquisition, production binaries, resources and application
sources were identical to the frozen SQL-owner generation. The source-manifest difference is SQL correctness
test registration in CMake. This diagnostic is not a new performance generation.
[Commands, full streams, identities and scope limits](../plan/evidence/cpp-startup-root-attribution-2026-10-03/README.md).

### Startup priority after the latest source audit

This is an implementation plan, not a completed owner replacement. The latest
complete startup capture records dependency graph load/parse at 9.792–10.044 ms
and subsequent admission/publication at 8.626–8.704 ms. Together they account
for 18.441–18.748 ms in this instrumented dependency scope. These are nested
diagnostic timings; neither this scope nor an earlier function census establishes
an application speedup or an exclusive whole-process cost.

The current source exposes three boundaries to replace:

1. `run_prepare_source_interfaces_before_entry` in `src/main.cpp` builds a path-keyed
   graph, resolves static edges, orders dependencies and publishes module owners.
   Its resolver child records 171 edge resolutions costing 2.423–2.598 ms in
   the captured runs. The subsequent semantic import table and execution consumer
   have their own representations. Counts of resolver calls are not proof that
   all calls duplicate work; compare their importer, spelling and canonical
   target before claiming removable repeated resolution.
2. The replaced `CheckedSourceProgram::lower_checked_graph` reconstructed a session graph from
   checked imports, namespace symbols and module dependencies, checks consistency,
   and computed dependency postorder. The predecessor measured execution-side module discovery
   was about 0.5 ms. Removing this consumer traversal alone cannot explain or
   eliminate the approximately 10 ms source graph load/parse scope.
3. `lower_checked_sessions_impl` discovers executable references, collects source
   type pointers, captures an owned checked type graph, constructs runtime identity
   maps and lowers every selected function body. Source checking and executable
   publication currently have distinct type owners. This ownership transfer is
   confirmed; unnecessary repeated type inference is not established by it.

The replacement compilation session must publish one immutable admitted program
containing canonical module IDs, source-ordered static edges, initialization order,
declaration/binding IDs, finalized type IDs and checked body records. Parsing and
checking produce those records directly. Execution consumes the admitted records
rather than rediscovering them from scopes or resolving source imports. Keep
recursive type structure, nominal declaration identity, module visibility and
alias identity explicit; runtime layout binding is a separate derived consumer
and must not mutate or borrow an unfinished checking type arena.

Prioritize the measured dependency owner before a wholesale lazy-CFG conversion.
Separate source read, lexing, parsing, resolver probes and semantic work within
that owner, with counts tied to canonical modules and edges. Only then select
which loader/parser/checker implementation to replace. The existing topology
algorithm is already near-linear; substituting a different sort without measured
benefit is not the selected work. The ordinary-function lowering child is about
2 ms in the retained subphase sample, so deferring that child alone is not a
credible explanation of the entire startup cost.

After canonical admitted publication, executable materialization may consume a
stable function ID and its finalized checked body. Before making CFG generation
deferred, checking must own a complete executable-capability proof for every
body, including uncalled bodies. If that proof currently lives only in lowering,
move it to admission first; do not turn deferred compilation into deferred error
discovery. No second source checker, repeated name resolution or permanent
legacy adapter may remain in the target path.

The acceptance boundary is unchanged: complete checking before effects, cold
first calls to all sampled routes, preserved diagnostics and initialization,
GC/closure/suspension safety, and equivalent retained/current/Node acquisitions.
Report readiness and first-response latency separately. Compile time moved to a
request is still product cost. SQL executable lifetime is a separate sustained
runtime workstream and does not qualify this startup replacement.

- One compilation session owns the canonical module graph, source buffers, checked syntax, bindings and type identities. Uncalled bodies retain the same checking and diagnostics before any user effects.
- A stable function ID selects immutable signature, closure/capture schema and checked body evidence. Executable materialization cannot redo import resolution or type inference.
- The materialization owner publishes an immutable executable function containing CFG, frame layout, suspension metadata and GC root maps. Root maps are mandatory before an activation or collection can observe that function.
- A function progresses from checked/unmaterialized to materializing, then ready or failed. It publishes once. Failure is explicit and terminal for that generation; waiting work receives the error rather than hanging or using an incomplete function.
- Runtime admission must reject unsupported executable capabilities before effects. Deferring CFG construction must not turn an uncalled static error or unsupported language construct into a later surprise. The supporting capability proof must be owned by checking, not a second execution path.
- Materialization involving values or runtime roots stays on the serialized runtime owner. Background compilers consume immutable published function snapshots with explicit lifetimes and generation guards; they never mutate checked syntax, scheduler state or a live frame layout.
- Checked source storage remains owned while an unmaterialized function can refer to it. Published executable bodies and type shapes cannot contain borrowed parser/semantic pointers. Native entries, tasks and suspended frames retain the executable generation they use.
- Globals, initialization ordering, default arguments, recursive calls, callbacks, captures, phi-edge uses, suspension spills, cancellation and failures keep their externally visible behavior.

## Migration and measurement gates

### Checked facts and complete AOT coverage: current boundary audit

Audit date: 2026-10-03, frozen invocation-owner generation. No production source is changed during its running benchmark acquisition.

The current expression checker clears contextual conversion evidence and visits child expressions on each checked use. Its context includes symbol storage types, expected types, guards and conversions. Reusing `ASTExpr::inferred_type` solely by AST pointer would restore the unsound node cache that the current owner removed. The measured type-computation scope is a candidate for deeper attribution, not proof that its visits are redundant.

[Rust's semantic type representation](https://rustc-dev-guide.rust-lang.org/ty.html) distinguishes source syntax from canonical semantic types. [Go's unified IR ownership](https://go.dev/src/cmd/compile/internal/noder/README) separates a canonical serialized writer from readers that consume the required type/body facts. The applicable mechanism is explicit semantic ownership, not removal of complete checking or an AST-pointer cache. A VJ checked-body owner must seal binding, contextual conversion, flow-state and type identities after validation; later lowering consumes those facts without creating a second inference owner. Rechecking genuinely different contextual uses remains necessary. Before replacing the current checker, measure repeated work under the same context and account for diagnostics, generic inference, narrowing and lambdas.

Source audit also confirms that `NativeContinuationCompiler::compile` builds one LLVM module and publishes it with `addIRModule` at runtime. Existing `NativeCodegenProgram::compile_impl` has a relocatable-object emission branch and an `addObjectFile` loading branch for its supported synchronous program subset. Neither establishes object/resume entry coverage for the whole checked application.

[LLVM object emission](https://llvm.org/docs/tutorial/MyFirstLanguageFrontend/LangImpl08.html) and [ORC object/resource ownership](https://llvm.org/docs/ORCv2.html) provide the mechanism for the missing AOT boundary: emit checked native entries into a relocatable object, load them under one resource owner, and publish the complete authenticated entry table. Object loading does not by itself prove language coverage, lifetime safety or performance.

| Candidate | Ownership/correctness effect | Decision |
|---|---|---|
| Set runtime continuation threshold to one | Retains runtime IR compilation and leaves coverage dependent on execution demand | Reject as full application AOT |
| Precompile runtime JIT entries before effects | Can move compilation earlier, but still does not establish an object catalog or loading contract | Insufficient for the requested AOT mechanism |
| Emit and load one checked application object catalog | Explicit entry completeness, failure publication and executable generation ownership; includes cold emission/loading cost | Implementation candidate after the frozen comparison; not implemented or measured |

The object-catalog implementation requires the following boundary:

1. One producer owns all admitted checked bodies, stable function IDs, frame/root layouts and signatures before user effects. Every required body is materialized and capability-checked before object emission; no unsupported body silently receives an interpreter fallback.
2. Refactor native continuation IR construction into one emitter shared by JIT and object generation. Each synchronous, asynchronous, closure and initializer entry uses the authenticated action ABI and canonical activation borrow; changing the compilation policy must not duplicate semantics.
3. Emit an object unit with a target/data-layout identity and a complete function-ID-to-symbol manifest. The loader validates the catalog against the admitted program, loads into a private resource generation, resolves every required entry, and publishes only after all resolutions succeed. Failed emission/loading publishes no entry table and releases only that private generation.
4. Entry addresses remain alive while their program generation has activations or suspended Tasks. Borrowed frame spans and host addresses are never serialized into the catalog. Calls and suspension return explicit actions before stack relocation or scheduler mutation; runtime services retain their checked ownership contracts.
5. The AOT execution policy uses the published table for every admitted entry. It must not retain the 64-entry runtime compilation path, compile on first invocation, or relabel generic interpreter execution as native coverage. Missing entry/service coverage is a failed admission gate, not a scoreable fallback.
6. Cold ordinary source measurement includes parsing, complete checking, lowering, object emission, loading, host setup and first-route demand. Valid-artifact startup is a separate product mechanism requiring source/dependency, target, ABI, frame/root and service compatibility validation; that artifact mechanism remains open.

Acceptance must include native object entries for direct/indirect and recursive calls, shared captures/globals, nested async suspension, phi resumes, host collection, invalid actions, failure/retry and teardown, plus missing/mismatched symbols and partial-load rollback. Retain the ordinary source application's output/error/lifecycle contract and disclose the entry coverage independently of the policy flag. LLVM compilation may worsen cold startup; no expected speedup is assigned from this design alone.

### Compiled entry and scheduler action contract (proposal)

The first bounded action protocol is now implemented in native codegen ABI version 3: ten named exits replace the generic cursor-only success value, and the common owner authenticates each action against its checked site after the borrow ends. Native Debug passed 60/60 and typed-slot Debug passed 58/58. [Implemented contract, evidence and remaining work](vj-cpp-continuation-action-owner-2026-10-03.md). The complete invocation/service owner and application object-entry coverage remain proposals, and this boundary has not been selected as the greatest measured performance bottleneck. Async compilation is still runtime-triggered after 64 entries in native, tiered and AOT builds. Generated host/aggregate calls publish the canonical cursor before calling the common owner. The full application AOT requirement remains unfulfilled; this generation has no comparative performance result.

[LLVM coroutine lowering](https://llvm.org/docs/Coroutines.html) separates saved state and resume entries, while leaving async control transfer to the frontend. Borrow that explicit control-transfer boundary without introducing a second LLVM-managed frame or assuming that coroutine intrinsics provide VJ scheduling. [LLVM ORC resource trackers](https://llvm.org/docs/ORCv2.html#how-to-remove-code) associate generated resources with explicit owners; unloading code still requires VJ to establish that no activation or continuation can use its generation. These mechanisms inform the following VJ proposal; they do not establish a performance benefit.

- A compiled entry borrows one canonical activation synchronously. Its successful return produces a bounded action with program generation, function identity and an exact call or terminator site. Actions distinguish invocation, return, suspension and failure. They contain stable IDs and scalar metadata, never pointers to live slot spans. The program owns the immutable checked site descriptors, argument-slot lists, target/signature facts and root maps. Dynamic function/closure identities remain runtime-validated.
- End the entire compiled borrow before processing an action that can push, pop or relocate activations, spawn a Task, suspend, settle or reclaim state. A host callback invoked inside generated code may collect only after canonical cursor/root publication and must not modify the borrowed activation stack. A callback needing reentrant language execution must return control to the owner first.
- Invocation uses the admitted site's argument slots and callee identity. For a synchronous child, the owner validates and privately constructs the child before advancing the caller and publishing its pending result. Async invocation preserves hot Task creation and completion identity. On failure there is no published child, result or advanced instruction. Returning writes the checked result once and retires the child only after the borrow ends.
- Suspension verifies Task arena/generation and completion type, publishes the resume cursor and liveness-spilled state, then hands control to the single scheduler owner. Settlement decodes the result once into that state. Failed or cancelled tasks retain the existing explicit lifecycle semantics; an action tag must not silently convert them to success.
- Generated arithmetic, phi selection, branches and admitted local operations execute inside the entry. Managed cells, globals, closures and aggregate operations use named runtime services with explicit collection/reentrancy effects, rather than an untyped instruction fallback. This proposal is incomplete until every current checked opcode and terminator has either native emission or a specified runtime-service contract. A generic return-to-interpreter action cannot qualify full AOT coverage.
- AOT emits object entries and resume entries for the admitted application, and publishes them as one compatible program generation before effects. Cold ordinary source timing includes checking, lowering, compilation and loading. Valid-artifact timing is a separate, explicitly validated product mechanism. Do not change the threshold to one and call runtime compilation AOT. JIT and interpreter policies consume the same language/ownership facts but retain their distinct compilation policies.

Implement the action owner and generated entries together, remove replaced cursor fallback production dispatch after parity, then qualify closures, indirect and recursive calls, globals/shared cells, nested async, phi resumes, host collection, failure/retry, cancellation and teardown. Verify object entry coverage against all admitted functions; record missing operations as incomplete. Retain all five flagged products and equivalent Node comparisons, accounting for cold first calls and compilation CPU. The expected metric is lower repeated owner dispatch and call conversion cost; its magnitude remains unknown. AOT cold startup may worsen, so no predicted speedup is assigned.

1. Measure startup-only demand and static CFG/root-map cost by function class on the ordinary entry, with bounded instrumentation separate from scores. The complete-run census is an upper bound on observed startup demand, not a startup classification.
2. Define and review the catalog/materialization interface and failure protocol against the existing scheduler, value owner and five backends. Preserve exact internal ABI admission. Do not make a permanent legacy adapter or competing interpreter.
3. Implement one owner incrementally, removing replaced production copy/representation paths after correctness gates. Every backend must disclose when it requires the remaining bodies; whole-program AOT may have a different demand boundary and must not hide its cost.
4. Verify all static dependency and uncalled-body errors before effects, plus first calls, recursion, escaping closures, GC, suspension, concurrent compiler admission, stable native generations and failure settlement. Include cold first requests to previously unused routes.
5. Compare retained predecessor/current products and Node through ordinary `vj run` on unchanged workloads. Record application readiness, first valid response for each sampled route, sustained CPU/throughput/p95, memory and graceful lifecycle. A startup reduction that moves work to the first request or worsens load cost is not an established overall improvement.

The complete catalog/CFG proposal is not implemented. The GC metadata component below is implemented; its scoped measurements do not establish the full proposal or overall language goal. Full application parity, hot artifacts, peak memory, additional applications/platforms and long duration remain open.

[Final product results](vj-cpp-llvm-registration-abi-results-2026-10-03.md). [Complete-run demand evidence](../plan/evidence/cpp-llvm-registration-abi-owner-2026-10-03/execution-demand-diagnostic/summary.json).

## Historical first-component plan: demand-owned GC root metadata

Historical plan recorded before implementation and comparison. The completed component and results are documented below. All checked
CFG bodies, call signatures, captures, global accesses and backend capabilities
remain validated before execution. This component changes only GC root metadata
ownership; it does not yet defer checked CFG construction.

A serialized runtime admission prepares root metadata before publishing any
activation, including initializers, indirect calls, closures and resumed tasks.
Each function transitions from unmaterialized to building to ready or failed.
Failure is sticky and reported before frame publication. Background code
compilers consume the immutable checked Function and do not read or mutate its
root-map cache. Root metadata remains alive with the program until every frame
and scheduler borrowing it has finished. Standalone scalar execution has no
managed-value root-map consumer.

First establish an eager diagnostic reference: record per-function root build
cost and a census at successful listener binding, then another at shutdown.
These snapshots are observational and enabled only by the existing census
option. Listener binding is earlier than a valid response; counts at that point
must not be described as complete readiness work. Diagnostic timings include
clock and synchronous output overhead and cannot establish a speedup.

Acceptance requires existing GC, phi-edge, closure and suspension correctness
gates, uncalled-error rejection, and ordinary-product comparisons including
first valid requests. The algorithm for root liveness remains unchanged; eager
construction and its ownership are replaced rather than retained as an alternate
production path. No performance improvement is claimed before equivalent tests.

## Historical rejected candidate and replacement decision

The first candidate defers maps but repeats mutable readiness checks at call
admission and root traversal. Twenty alternating retained typed-slot public-read
pairs (400,000 validated responses, diagnostics disabled) find a startup benefit
and a sustained regression. Paired demand/eager medians are 0.9464 for first
valid readiness, 0.9513 for all sampled paths ready, 1.0581 for CPU per valid
response, 0.8708 for throughput and 1.1217 for p95 latency. End RSS is 0.9737.
These results reject adoption as an overall performance improvement. The source
identifies repeated checks and a changed function stride; their individual
causal contribution is unmeasured. Preserve this acquisition and generation.

The replacement owner is the activation factory. Build metadata into a private
RootMetadata containing the root-map vectors, then publish a unique immutable
owner only on successful completion. An activation borrows a nonnull immutable
descriptor installed by its sole factory. GC and closure traversal consume that
descriptor without consulting mutable preparation state. All initializers,
first calls, synchronous fallbacks, async calls and closures use this factory.
A successful native direct call keeps its existing native-root owner and does
not require typed-frame metadata. Body installation cannot replace a published
owner; program destruction follows all borrowing frames and schedulers.

Preparation failure publishes neither metadata nor a frame. Retry may perform
normal execution-instance setup, but must not repeat metadata construction.
Allocation injection must distinguish those setup allocations from the root
metadata allocation stages. This was the approval boundary before implementation. The completed activation-owner component and scoped qualification are recorded below.

## Activation-owner component: retained comparison

Implemented: the activation admission factory publishes a PreparedActivationFunction
containing the canonical function index, immutable checked Function pointer and
immutable RootMetadata pointer. The frame constructor accepts that descriptor,
not an independently selected function. Root visitors borrow the descriptor;
background compilers continue to read immutable Function data only.

RootMetadata is built privately and published as unique_ptr<const RootMetadata>.
Failure leaves no metadata or frame published. First admission occurs before
execution-global allocation, so the scalar failure fixture still verifies
allocation-free sticky retries. Native successes do not construct typed-frame
metadata. The retired hot-state checks and partially built map vectors are absent.

The final component passed typed-slot Debug 56/56 and native Debug 51/51,
first/repeat/unused ownership checks, 25 successive root-allocation failure
stages for the scalar fixture, 100 ordinary-source gates and 130 retained/current
HTTP responses across five backends. Phi, closure, shared-cell and suspension
correctness are covered by the typed-slot suite; the scalar failure fixture is
not a substitute for those gates.

Three real typed-slot runs prepare 88 maps by listener binding and 135 by
shutdown, rather than 455 before execution. Each includes 10,000 validated
public-read responses. Instrumented root-building time is 0.187–0.223 ms by bind
and 0.398–0.457 ms by shutdown, versus eager total 2.155–2.344 ms. Clock scope
now includes the private metadata allocation; these diagnostics are not a
comparative startup score.

Twenty alternating retained eager/current public-read pairs produce 400,000
validated responses with diagnostics disabled. First-valid readiness medians
are 44.2045 and 43.2060 ms; the paired ratio is 0.9705, bootstrap 95% interval
[0.8938, 0.9960]. All sampled paths ready is 45.9438 versus 45.0803 ms, paired
0.9729 [0.8997, 1.0001]; its interval does not establish a reduction.

Throughput medians are 18,076.2 and 18,018.0 requests/s, paired 0.9958
[0.9920, 1.0004]. CPU medians are 0.084 and 0.085 ms per valid response,
paired median 1.0000 [1.0000, 1.0119]. p95 medians are 1.40594 and 1.40869 ms,
paired 1.0030 [0.9952, 1.0080]. End RSS medians are 46,882,816 and 45,342,720
bytes, paired 0.9659 [0.9641, 0.9703]. These results remove the first candidate's
large regression; they do not claim improved sustained performance or peak RSS.
Readiness polling and CPU counter granularity limit precision.

Current implementation still validates and builds all checked CFG bodies eagerly.
Full semantic admission and CFG construction remain the next startup owners to
investigate. No Rust code was changed. Broader parity, effective-artifact startup,
peak memory and long-duration behavior remain unqualified.

[Final component results and remaining gaps](vj-cpp-root-metadata-activation-results-2026-10-03.md).

## Upstream checking investigation after graph admission

Status: source findings and historical diagnostic evidence; no additional
performance improvement or implementation is established here.

The retained SQL-owner generation's complete diagnostic streams contain 53
module records per run. Module type-context initialization totals only
0.008–0.009 ms, analyzer creation 0.003–0.007 ms and built-in registration
0.290–0.320 ms. These observations exclude repeated type-context allocation
as an explanation for the measured multi-millisecond frontend cost. They do
not establish costs for the current graph-owner generation. Module validation
pass totals are 4.277–4.553 ms; declaration collection is 1.591–1.636 ms and
type resolution 2.215–2.300 ms. All are nested, instrumented wall durations;
parent/child subtraction is not exclusive CPU attribution.

Source inspection finds that `semantic_pass_validation` first scans listener
effects, then calls `semantic_validate_decl` before timed declaration type
checking. For function declarations the former performs three workflow rule
walks: controls, input placement and output placement. It does not perform a
second complete type check. No measured per-walk costs currently justify
calling those walks the main startup bottleneck or deleting their diagnostics.
The frontend still owns a path-keyed preparation graph, then publishes checked
semantic edges consumed by executable admission. Parse and timed declaration
identities in the retained captures are unique; repeated parsing/checking is
not demonstrated by those captures.

[Go's compiler boundary](https://go.dev/src/cmd/compile/README) and
[Rust's signature collection versus body checking](https://rustc-dev-guide.rust-lang.org/hir-typeck/summary.html)
support distinct owners for declarations and checked bodies.
[Rust records coercion adjustments](https://rustc-dev-guide.rust-lang.org/hir-typeck/coercions.html)
for later explicit lowering; a VJ body owner can likewise publish validated
conversion evidence instead of asking each consumer to infer it again.
[Rust's MIR checking](https://rustc-dev-guide.rust-lang.org/borrow_check/type_check.html)
also demonstrates that a later check can have a different proof obligation;
not every second pass is redundant.

The next causal investigation must measure the current ordinary frontend's
resolver calls, node visits and exclusive child costs, including listener and
workflow validation. Retain complete static checks and all current rejection
fixtures. Select a single compilation-session owner or a fused validation walk
only after its eliminated work and diagnostic obligations are explicit.
Executable CFG/materialization remains a separate proposal; zero entries in
one sampled run do not permit removing checked functions or estimating a gain.

## Checked call facts and async ownership: corrected current-path audit

Status: source audit corrects the previous candidate's premise. No production
async rewrite or performance improvement is implemented by this audit.

For `VJ_CPP_PRODUCT_EXECUTION`, `async_await_prepare_imports` returns before
Promise injection and `async_await_desugar_program` returns before its legacy
wrapper/body transformation. The selected C++ pipeline already keeps original
async functions. `type_check_func_decl` publishes Task<T> as the callable result
while checking body returns against T. `CheckedExpressionCfg::lower_function`
marks the function asynchronous and uses the checked Task completion type;
source-program signature publication likewise separates Task identity and body
completion. Runtime scheduling consumes that direct representation.

The earlier statement that current C++ startup rewrites source async wrappers
was incorrect. That implementation is in the legacy branch. Do not implement
another direct async path or claim its removal will accelerate these products.
The existing direct completion regression covers eight programs and three
inputs each; strengthen it to assert source declarations, async flags and return
type syntax remain unchanged and no Promise import is injected. This guards
the selected source/checking boundary, not legacy wrapper behavior.

The remaining source findings still apply: async legality is checked after
declaration collection, function effects are propagated after declaration
collection and type resolution, and listener calls are inspected before body
checking. Effect resolution reconstructs names in the global symbol table;
body checking publishes checked targets, signatures and conversion evidence.
Two passes do not prove redundant work: later type/signature facts may be needed.
No single relocation of passes is selected without preserving their obligations.

The revised architectural candidate is a single checked-body/call-fact owner
feeding effect analysis. Keep the current direct async CFG and Task/body result
contract. Define stable function/call-site identities, selected declarations,
unknown targets, imported ownership, coercions and lexical scope facts. Compute
recursive effects from those published facts and validate async/listener uses
without a second spelling-based resolver. Callable values, overloads and local
shadowing must retain their checked dispatch behavior; unknown targets cannot
be inferred pure or nonblocking. Scope/lifetime and failed-publication rules
must be specified before replacing the current effect owner.

[Go's compiler stages](https://go.dev/src/cmd/compile/README) separate checked
source facts from IR/runtime lowering. [Rust's recorded coercion adjustments](https://rustc-dev-guide.rust-lang.org/hir-typeck/coercions.html)
provide another example of later consumers using owned checking results.
These mechanisms support the revised ownership candidate; they do not select
VJ's effect policy or predict a performance gain.

Next design requirements are checked-fact completeness, recursive effect
semantics, imported/overloaded/indirect calls, listener registrations, async
Task completion, borrowed metadata retirement and error-before-effects gates.
Retain all current direct async execution and suspension tests. Count actual
resolution/node visits before estimating savings. The measured listener child
is 1.140–1.202 ms; special rules are only 0.065–0.074 ms. These durations do not
explain the whole frontend or runtime gap and cannot justify unrelated rewrites.
