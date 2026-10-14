# C++ Tier Promotion Redesign

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Status and confirmed problem

Design proposal; not implemented or benchmarked. The ordinary tiered strategy counts 32 calls, builds a reachable subset, constructs a typed interpreter handle and immediately submits optimizing native code generation in its worker. There is no installed fast-native tier followed by a separately justified optimizing promotion. Installed function state is just cold/compiled/unsupported/compiling; it does not represent native code versions. The shared session skips IDs already compiled, so simply changing its optimization mode cannot create genuine later versions of those functions.

On the current representative workload, 39 optimizing jobs consume about 850 ms compiler-thread CPU. This confirms a real cost but not its exact share of the harness load interval. A fixed low call count treats a tiny host wrapper and an expensive numerical function alike, without estimating compilation cost or execution savings. Raising that constant alone would not repair this design.

## Mature mechanism

V8 separates lightweight baseline compilation from optimizing tiers and explains the tradeoff between compilation time and execution speed. Sparkplug shares interpreter frame conventions; Maglev occupies a faster optimizing tier before the peak optimizer. VJ should borrow the separation of responsibilities and common frame ownership, not V8's thresholds or speculative dynamic-type machinery. [Sparkplug](https://v8.dev/blog/sparkplug), [Maglev](https://v8.dev/blog/maglev).

## Required state and ownership

Represent each checked function with an immutable declaration ID and a versioned installed entry. Runtime-owned slots expose interpreted, fast-native and optimized versions through the same checked call/frame/root contract. Compilation jobs carry function ID, requested tier, input revision and generation; completion installs only if those identities still match. Failed optimized compilation leaves the fast entry available.

Old entries remain alive until active frames and dependent compiled callers release them. Prefer stable dispatch cells for cross-function calls so later promotion does not require recompiling the entire reachable graph. Recursive SCCs must be publishable atomically, with a correct interpretation/fast fallback until every referenced entry is valid. Code storage reclamation and shutdown join belong to the compilation owner. GC safepoints and failure propagation cannot differ between tiers.

## Promotion policy

Fast-native admission removes decoding for supported functions with bounded compilation cost. Optimized promotion must consider execution work, observed tier cost and code-size budget rather than invocation count alone. Backedge work contributes separately from entry calls. Exact budgets are unselected until equivalent short-lived and sustained application runs establish amortization. Keep compilation CPU in total product accounting.

Do not replace tiered with the native flag or call fast-only execution a completed optimizing tier. Retire the old one-shot optimizing subset path after the versioned owner passes correctness and benchmark gates.

## Implementation order and acceptance

1. Specify versioned function entries, stable call cells, recursive publication and code reclamation; map current ABI callers.
2. Implement fast-native installation using shared checked-frame/root ownership.
3. Implement independent optimized versions and retain old entries for active frames.
4. Add measured work accounting and bounded promotion admission.
5. Verify recursion, nested host allocation, stale completion, compile failure, teardown and tier transitions.
6. Compare all five ordinary flags on fixed cold-source and sustained workloads; separately disclose compile CPU, request CPU, p95, startup, code memory and coverage.

AOT requires a separate explicit artifact lifecycle; the existing background subset behavior is historical implementation evidence, not the target AOT architecture.

## LLVM 18 implementation boundary

Local installed LLVM 18 headers confirm `createLocalIndirectStubsManagerBuilder`, `IndirectStubsManager::createStub/updatePointer`, and `LLJIT::addIRModule(ResourceTrackerSP, ...)` are available. Shared-session VJ calls now target stable stub symbols containing session and declaration identity. Implementation symbols additionally contain the compilation module identity. Each compilation transaction uses a dedicated tracker; subset handles share the LLJIT and stub-manager owners. Function presence remains an unordered set, not a versioned entry owner.

Use session-owned stable stub symbols for calls and unique implementation symbols containing declaration/tier/generation. A compilation transaction allocates a dedicated resource tracker, emits implementation bodies and wrappers, materializes all required implementations, then exposes them through stable stubs. Initial recursive publication must not let user execution begin while stubs are unresolved. Failed transactions remove only their own tracker and preserve previously installed entries.

The stub uses the existing internal typed ABI `(execution_context, depth, typed arguments) -> status/payload`, not the public boxed wrapper ABI. Parameter/result signatures must be fixed by declaration before registering the stub. Publishing a different ABI into an existing stub is prohibited. Existing checked program wrappers continue boxing/unboxing and validating managed roots.

The compilation worker owns LLVM mutation. The runtime owner acknowledges installed versions before dispatch. Old trackers cannot be removed merely when the current stub changes: active calls and retained entry wrappers may still reference them. Define epoch/reference retirement before enabling mid-execution reclamation; until then the planned owner retains version trackers to session teardown with a bounded admission budget, explicitly accounting code memory. This is a staged lifecycle design, not a completed reclamation implementation.

References: [ORC design and resource tracking](https://llvm.org/docs/ORCv2.html), [indirect stub interface](https://www.llvm.org/doxygen/classllvm_1_1orc_1_1IndirectStubsManager.html). Current online LLVM documentation can describe newer APIs; implementation must compile against the checked local LLVM 18 interfaces above.

## Implemented ABI foundation checkpoint

The shared native session now owns a declaration-ID-to-scalar-ABI registry. Before reusing published code it checks result type, parameter count and every parameter type across subsets. Mismatch rejects before module publication and preserves the session. This establishes internal machine-call compatibility; it does not prove nominal source type identity or implement code versions.

The focused native suite passes under both fast and optimizing session policies. Its regression reuses an existing integer function ID with a boolean-result ABI and requires rejection, unchanged published count, successful subsequent compatible compilation, and result 42. Existing retained wrappers also execute after session-owner destruction. Read-only C++ review found no blockers in the registry change. Versioned symbols, stable stubs, tier transitions and reclamation remain unimplemented. No performance gain is claimed for this correctness foundation.

## Compilation resource ownership checkpoint

Each native compilation now creates a dedicated LLVM resource tracker and passes it to `addIRModule`. Publication failure attempts to remove only that transaction's resources and reports removal errors; the existing conservative session-poisoning policy remains. Successful compiled handles retain their trackers and shared LLJIT owner. They do not explicitly remove code on handle destruction, because other compiled callers can still reference it.

The focused native target rebuilt successfully and its executable exited with status zero after this change. Existing retained-wrapper cases cover successful code lifetime; an injected materialization failure has not yet verified rollback. Resource ownership alone does not implement tier promotion, safe active-frame reclamation, or a performance improvement. The subsequent stable-stub implementation is recorded below.

## Stable call entry checkpoint

Shared-session calls and public wrappers now use LLVM local indirect stubs with the existing typed internal ABI. Each newly compiled body has a module-specific symbol. All new bodies materialize before any new stub pointer is installed. ABI validation still precedes publication. Existing identities continue reusing their installed bodies; promotion is not yet enabled.

Compiled handles retain both LLJIT and the stub manager after session-owner destruction. Failed transactions retain the conservative poisoned-session policy; allocated stubs remain until owner teardown. Updating an existing live entry will need an explicit publication and rollback contract before promotion is implemented.

The native target built and the focused executable passed. A new regression runs mutually recursive functions through a shared session under both fast and optimizing policies, destroys the session owner, and checks both even and odd inputs through the retained compiled handle. Read-only C++ review found no blockers in initial stub publication. No ordinary-path benchmark has been rerun for this source revision, and no speedup is claimed.

## Prepared replacement and owner installation checkpoint

`CompiledProgram::prepare_replacement` now emits a new implementation for already installed declaration identities without changing their stable entry pointers. Scalar ABI mismatches and unknown declarations reject before publication. A module-owned code-generation policy selects LLVM fast or optimizing machine-code generation within the same symbol session; the session default remains the policy for initial compilation.

`install_replacement` is a separate runtime-owner operation. The caller must synchronize completion handoff, retain the session while the compiler uses it, and install only at a safepoint with no executing VJ frame. It checks session identity and the captured session-wide installation generation, preflights every stable stub, then updates entries. A completed installation advances the generation; another completion prepared against the preceding generation rejects as stale. This conservative generation applies to the whole session, so even independent pending replacements can become stale. Per-declaration admission and rescheduling remain scheduler work.

The session poison state is atomic because preparation failures and owner installation access it from different threads. A missing stub during pointer updates is treated as an ownership violation and poisons the session. This is not a recoverable multi-entry publication protocol for arbitrary concurrent installation. Old implementation resources remain alive in the shared LLJIT; active-code reclamation and a code-memory budget remain incomplete.

The focused native executable passed after rebuilding. Its new regression compiles a fast body returning 42, prepares an optimizing body returning 43, and prepares another fast body returning 44. It verifies 42 before installation, 43 through the original wrapper after installation, stale rejection of the second completion, unchanged declaration count, and continued execution after replacement handles and the session owner are destroyed. Deliberately changed constants test pointer replacement; production tier promotion must preserve the same checked program semantics. Read-only review found and resolved the poison-state data race and reported no remaining blockers under the owner/safepoint contract. Concurrent handoff and installation have not been exercised by this test.

At this API checkpoint the product scheduler did not yet call these APIs. Scheduler integration follows below. Five-strategy ordinary-path benchmarks must be rerun for the integrated source revision.

## Scheduler integration checkpoint

The `cpp-tiered-jit` source path now creates its shared session with FAST code generation. Its initial hot-call compilation installs fast native bodies. Compiled functions accumulate an estimated work counter using their checked root instruction count per dispatch. At 1,048,576 estimated instructions, an eligible fully fast subset can submit an optimizing replacement. This provisional admission budget is not a measured break-even point; loops and internal callee invocations are not dynamically counted.

Optimization admission requires no outstanding compilation jobs, preventing simultaneous replacements against the same session generation. Runtime completion processing is deferred while any backend frame is active, including reentrant host dispatch. At a safe owner boundary, successful preparation installs through the existing stable entries. Preparation or installation failure marks promotion failed while preserving compiled fast execution. Replacement handles have their own matching destruction path; shutdown joins the worker before destroying pending handles and the session.

`optimized_function_count` reports owner-side installed state. The new scheduler regression repeatedly executes the same checked caller and callee, requires every fast/pending/optimized call to return 42 successfully, and requires at least two installed optimized functions. The test passed with the Debug tiered build. The native-baseline build and its native and scheduler tests also passed after these source changes. Read-only C++ review reported no blocking findings. Failure injection, reentrant installation deferral, and GC during promotion are not covered by this regression.

At this scheduler checkpoint, remaining limitations included promotion of a fast root whose subset already contained optimized callees; the selective replacement checkpoint below resolves that restriction. Dynamic backedge work, measured compilation-benefit admission, code-memory bounds, and retirement remain incomplete. Source verification subsequently corrected an earlier ownership claim: fast compilation copies an owned CFG view but does not create an interpreter. An interpreter is created lazily only on the standalone fallback execution path. No product binary or five-strategy benchmark had been rebuilt for this checkpoint, so prior benchmark scores do not describe this source revision.

Reproduction:

```sh
cmake --build zig-out/performance/cpp-tier-promotion-2026-10-02/cmake-tiered --target vj_cpp_strategy_call_executor_test -j 2
zig-out/performance/cpp-tier-promotion-2026-10-02/cmake-tiered/vj_cpp_strategy_call_executor_test
cmake --build zig-out/performance/cpp-native-codegen-tier-2026-10-01/cmake-native-make --target vj_cpp_native_baseline_test vj_cpp_strategy_call_executor_test -j 2
zig-out/performance/cpp-native-codegen-tier-2026-10-01/cmake-native-make/vj_cpp_native_baseline_test
zig-out/performance/cpp-native-codegen-tier-2026-10-01/cmake-native-make/vj_cpp_strategy_call_executor_test
```

The first combined tiered build request also named `vj_cpp_native_baseline_test`, which is not a tiered-configuration target; it ended with a missing-target error after successfully building the scheduler test. Native tests were subsequently built and run in their native configuration as recorded above.

## Selective replacement checkpoint

Preparation now accepts an optional canonical-declaration identity selection. Nonempty selections reject unknown or duplicate identities; an empty selection retains the API's replace-all behavior. Selected bodies get new implementation symbols, while unselected declarations remain references to existing stable entries and do not emit new bodies. The C ABI carries the same selection.

Scheduler admission permits already optimized callees. It selects only fast declarations, marks only those pending, and preserves optimized states while installing the selected versions. This avoids regenerating an optimized callee merely because another caller becomes hot.

The tiered scheduler regression now promotes the callee first, requires exactly one optimized declaration, then promotes its fast caller and requires at least two while all responses remain 42. It passed. The native replacement regression supplies two declaration bodies with changed constants but selects only identity 77; it verifies identity 88 still executes its original constant 42. Native and scheduler baseline tests rebuilt and passed. Read-only C++ review reported no blocking findings. These are correctness tests, not performance benchmarks.

## Ordinary product diagnostic checkpoint

The guarded `cpp-tiered-jit` ReleaseFast product build completed. Its ordinary cold-source application run validated 10,000 response bodies and headers across the fixed 19 public-read paths, used no source cache, and exited normally without a signal or forced shutdown. Optional compilation diagnostics recorded 43 successful jobs, including two optimizing replacement preparations, with 311.650004 ms of compiler-thread CPU. This single instrumented sample is not an old/new comparison; it does not establish a speedup or separately measure installation completion.

Raw application results, compiler records, and binary hashes are retained in `docs/plan/evidence/cpp-tier-promotion-product-diagnostic-2026-10-02*`. A fresh five-strategy stage at `zig-out/performance/cpp-tier-promotion-five-2026-10-02` freezes 7,272 source identities. All five ReleaseFast ordinary product flags built successfully and their three executable identities were retained. Fifteen namespace/semantic fixtures passed. All five variants passed both pending-database-response graceful shutdown and client-abort shutdown cases. The ten-pair-per-strategy uninstrumented comparison and ten-pair previous/current tiered A/B completed; [results and remaining gaps](vj-cpp-tier-promotion-five-result-2026-10-02.md) record the measured CPU benefit and continuing failure of the tiered Node CPU gate.
