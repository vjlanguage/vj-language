# Native function calls with a shared frame contract

Status: proposal. No runtime implementation or performance gain is established.

## Evidence and decision boundary

The current v5 ordinary product has phase-qualified small-read CPU profiles. A separate current-control acquisition validates 24,000 responses and records 16,008 SELECT/query calls on both sides after excluding five Node startup PRAGMAs. Metadata row shapes still differ, and SQLite VM work has not been reconciled.

The execution census records 1,120,846 function-entry events and 2,315,124 continuation calls during 12,000 load requests plus startup/readiness, with zero scalar native-direct-call attempts and zero continuation compile failures. The hottest entry events include field construction, text conversion and count extraction. Current execution returns compiled Call/Return actions to `execute_program_step`; direct call admission rechecks target/body/signature and creates a shared activation. These observations make the call boundary a concrete investigation target, not yet the proven largest excess cost.

Sources: `docs/plan/evidence/cpp-small-read-sql-census-20261007T232206Z/census-summary.json`, `engine/cpp/src/typed_slot_interpreter.cpp` and current-v5 phase-ranking records. The ten-round uninstrumented comparison is complete: current selected CPU paired median is 1.228347 and all 50 core floors pass. See `cpp-small-read-current-equivalent-score-20261007T232434Z/comparison.md`. Do not derive a promised speedup from census timings or multiply sampled call costs into total CPU.

## Mature mechanisms and alternatives

[V8 Sparkplug](https://v8.dev/blog/sparkplug) uses interpreter-compatible frames and a calling convention shared across execution tiers. The useful mechanism is a common frame/root contract that allows generated execution to make ordinary calls without translating each language call through an outer interpreter loop. Its frame choice also constrains register placement and ties generated code to the runtime ABI.

[LLVM garbage-collection integration](https://www.llvm.org/docs/GarbageCollection.html) distinguishes explicit root structures from generated stack maps. Explicit roots are more portable but add maintenance work; stack maps need platform/runtime integration. [LLVM statepoints](https://www.llvm.org/docs/Statepoints.html) require correct live-reference identification and relocation integration; invoking an intrinsic alone does not establish collector safety.

Compare three designs before implementation:

1. Remove repeated static checks only: small scope, retains the frequent interpreter call/return boundary and frame construction. It cannot be assumed to remove the main cost.
2. Compile synchronous calls against one frame/root ABI: addresses the structural boundary, supports managed values, requires reentrant host calls and precise frame lifetime. Selected candidate for investigation.
3. Whole-program native lowering and optimization: enables inlining and direct linking, but may increase source startup cost and entangle admission with expensive optimization. Retain as an alternative; evaluate source startup and workload coverage before selecting it.

## Candidate boundary and invariants

The immutable admitted program owns function identities, exact concrete signatures, slot layouts, root descriptors and stable entry-table slots. Validate static direct-call signatures when publishing executable bodies, including decoded artifacts; retain runtime authentication for dynamic closures, capabilities and value owner/generation identities. Never treat untrusted artifact metadata as prevalidated.

Each execution session owns a stable frame arena and an explicit active-frame chain. Frames contain function identity, checked slot storage, cursor/root descriptor and caller linkage. Frame addresses cannot change while generated code or a host callback borrows them. Storage reclamation is LIFO after return/failure, with explicit depth and allocation-failure handling. Do not allocate one new vector per register category at every language call.

A compiled synchronous call enters the target through the shared entry table and returns a typed status/result. It does not return a Call action to the outer interpreter for every language call. Uncompiled functions use the normal tier transition under the same frame ABI; this is an execution tier, not a second product selector or Rust fallback. Compilation publication preserves stable identities and never replaces borrowed frame storage.

Before any collecting or effectful host call, generated execution publishes the complete live managed-slot set and checked cursor. Collector roots include the active native chain, interpreter frames, task frames, globals, closures and accepted native operations. Current values are handles; do not silently adopt moving-pointer assumptions. Initial explicit roots must remain correct independently of a future LLVM stack-map implementation.

Synchronous native callees cannot retain native-stack frames across suspension. Async task creation and await remain scheduler operations with owned suspended state. An async caller may invoke synchronous native callees while active; their frames must retire before it suspends. Cancellation polling, first-cause propagation and resource retirement are separate required contracts and cannot be replaced by dropping frames.

Failure exits unwind all newly entered frames and roots exactly once, preserve caller error identity, and leave pending native owners registered until completion acknowledgement. Closures retain their checked environment and owner identity. Return values remain rooted until transferred into the caller slot. Recursive and mutually recursive calls use the same rules.

## Migration and acceptance

First establish the shared frame layout and admission checks with interpreted execution, then lower synchronous native calls against it. Integrate managed host reentrancy/root publication before expanding to full handlers. Remove the replaced scalar-only call owner after the new owner passes its semantic and representative-workload gates. Avoid permanent duplicate call selectors.

Required gates include ordinary source and artifact calls with scalars, strings, records, variants, arrays, closures, recursion, generic concrete instances, errors and allocation failure; forced collection inside nested host calls; return-root transfer; cancellation polls; native worker completion during reentrant execution; no dangling frame borrow; and source/artifact/install workload validation.

Reprofile the unchanged business workload and repeat the fixed uninstrumented matrix. Publish startup, CPU, throughput, p95 and memory separately. A faster call component does not qualify a slower overall application.

## Product disposition

This is an internal compiler/runtime boundary for backend services and automation, not a new language feature or standard-library API. A single checked frame contract improves agent inspection and repair by making roots, ownership and failures explicit. Complexity includes reentrant host calls, publication synchronization and frame lifecycle. Adoption remains conditional on measured cost attribution and correctness/performance gates.


## CPU attribution acquisition requirements

Status: proposed measurement protocol; no new CPU attribution result.

The expanded D14K score acquisition is still running. Its uninstru-mented score must finish before a separate profiler acquisition begins. Historical inclusive execution, SQLite, dispatch and collection percentages overlap and must not be added or treated as the allocation of excess CPU.

Apple's [Recount interface documentation](https://github.com/apple-oss-distributions/xnu/blob/main/doc/observability/recount.md) distinguishes task and thread counters. The [`fill_taskthreadinfo` implementation](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/kern/bsd_kern.c) constructs thread user/system times in nanoseconds from `THREAD_BASIC_INFO`. A future diagnostic observer must retain units and precision explicitly rather than applying the process Mach-time conversion to those thread fields.

The proposed observer should identify stable thread IDs, preserve enumeration/query failures and thread births/exits, and bracket every query with the same retained clock protocol. Thread totals must reconcile against process totals with unexplained residual retained as unknown. Counter observations and stack samples are non-atomic; unresolved symbols, blocked stacks and incomplete window coverage remain separate categories. Permission/API support and observer cost require admission on the installed OS before profiling either runtime.

Both runtime acquisitions must retain validated request counts and route distributions for the exact admitted profile window. Per-response CPU attribution requires matching those boundaries; total-run response counts cannot normalize a shorter sample window. Until this protocol is implemented and admitted, the managed call boundary remains a conditional design proposal and the historical excess-CPU cause remains unresolved.


### Thread observer admission checkpoint

`scripts/benchmarks/thread_metrics_darwin.cpp` is an independent diagnostic tool. `evidence/cpp-thread-observer-admission-20261008T010330Z/` records a clean build, same-user kernel API admission, exact agreement with child-reported native thread IDs, invalid-input rejection, and controlled CPU reconciliation. Thread counters are in nanoseconds at reported microsecond precision, while query clocks remain Mach ticks. The isolated 500 ms calibration has a 625 ns process-minus-thread residual; this is not workload attribution.

The installed public SDK omits unique-ID enumeration. The tool explicitly admits XNU private flavor 28 on the current kernel and rejects unsupported operation instead of treating reusable pthread addresses as unique IDs. Queries are non-atomic and endpoint stability cannot detect every short-lived thread. Actual VJ/Node diagnostic windows still require matching response/route counts, counter reconciliation and stack coverage before selecting the managed call-boundary proposal. No production or benchmark path changed.

## Current C++ source and CPU-profile checkpoint (2026-10-08)

[Running-sample real application profiles](../plan/evidence/cpp-real-cpu-profile-20261008T013328Z/README.md) (unavailable) validate 180,000 responses and retain 4,393 VJ and 3,196 selected Node CPU samples. Current ActivationStorage uses one contiguous PMR allocation from a shared execution-global pool, not multiple per-category vectors or a newly shared_ptr-allocated frame. Call/Return still crosses the outer executor; host calls convert raw typed slots to tagged ABI values and decode the result. Six disjoint driver/call/frame/host-conversion leaf families total 403 weighted ms, about 14% of VJ main sample weight; this is statistical evidence for a candidate boundary, not exact removable CPU or a complete explanation. Serialization, I/O, values, allocation and unknown code remain separate owners. All earlier measurement-protocol running-state notes above are historical; current D14K scoring and CPU acquisition have terminated. Adoption remains conditional on representative correctness and ordinary-product before/after results.
