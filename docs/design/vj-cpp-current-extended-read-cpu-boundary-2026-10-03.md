# Current C++ execution costs and compilation coverage

Date: 2026-10-03. Status: completed current-generation diagnostic acquisition and source audit; proposed next investigation. No production implementation or performance gain in this checkpoint. Rust/Cargo remain unchanged.

## Experiment

Native baseline, whole-program-AOT and Node each execute 500,000 validated responses through the unchanged 19-path public-read workload, populated-response-contract-v2, concurrency 16. They run serially against frozen validation-cost-owner products using ordinary source `vj run vjblog/api.vj`, complete static checking, normal host I/O and graceful shutdown. No prepared path or response cache is introduced.

Time Profiler attaches to the verified application descendant of an owned driver process group for a 12-second Running-thread window. Waiting-thread sampling is disabled. Each raw XML row must have the recorded PID, Running state and 1 ms weight. Source/product/resource identities match before and after each acquisition. The sole source delta from the performance generation is the existing direct-async assertion test; production and workloads are unchanged.

The raw benchmark driver is unaware of external profiling and emits its ordinary scoring labels. These runs are explicitly instrumented diagnostics and cannot replace uninstrumented comparative scores. There are no recorded request counts confined to the sampling window, so sampled weights cannot become per-response CPU cost. One window per lane does not establish variability across runs.

## Disjoint sampled ownership

Percentages are shares within each process's sampled Running-thread weights. Categories use named ancestors and do not have identical cross-language boundaries. They must not be subtracted to explain the Node CPU gap.

| Sample owner | Native | AOT | Node |
|---|---:|---:|---:|
| database | 32.16% | 32.68% | 62.64% |
| host_value_runtime | 19.46% | 19.56% | Not separately classified |
| checked_execution_scheduler | 14.87% | 15.10% | Not separately classified |
| strategy_native_execution | 8.02% | 7.63% | Not separately classified |
| http_transport_dispatch | 18.03% | 17.51% | Not separately classified |
| collector | 7.04% | 7.04% | 2.44% |
| compiler | 0.41% | 0.47% | Not separately classified |
| language_runtime_or_js | Not separately classified | Not separately classified | 26.91% |
| transport_native_services | Not separately classified | Not separately classified | 8.01% |

| Process | Running samples | Unknown leaf samples | Samples with any unknown frame |
|---|---:|---:|---:|
| cpp-native-baseline | 16335 | 1100 | 4276 |
| cpp-whole-program-aot | 16062 | 1048 | 4170 |
| node-equivalent | 12430 | 782 | 11479 |

No backtrace is missing. Unknown machine frames can be classified through known ancestors; this is especially material for Node. A small `other` category does not imply complete symbolization. Native/AOT have similar partitions, but this is neither statistical equivalence nor proof of a common unique bottleneck. Database samples are substantial in both processes; database share alone cannot identify the cause of a cross-language difference.

Within native, the matched `execute_program_step` operation partition is 8.61% including descendant work, while its exclusive leaf is 1.95%. Native collector tracing and sweeping operation partitions are 3.26% and 2.84%. These are evidence for deeper call/root investigation, not independent costs that may be added to their enclosing categories.

## Exact current compilation boundary

Two source owners coexist. `strategy_call_executor.cpp` admits synchronous scalar-compatible call-graph subsets and rejects async roots. Separately, `typed_slot_interpreter.cpp` starts continuation compilation at 64 actual entries for native, tiered and AOT policies. Typed-slot and trace policies do not enable that continuation compiler. Treating the synchronous subset's rejection as absence of all async machine execution is incorrect.

The continuation compiler currently covers all 25 checked opcodes by these mechanisms:

| Mechanism | Operations |
|---|---|
| Direct machine operations | Constants, function/host identities, integer arithmetic/comparison, boolean operations, phi |
| Shared runtime helper within compiled control flow | Host calls, record primitives, array primitives |
| Conditional return to common owner | Local loads/stores when backed by shared cells |
| Return to common owner | Global load/store, resume value, direct/indirect call, closure construction |

Branches compile directly. Return and suspension hand state back to the scheduler. This preserves canonical activation ownership but leaves runtime transitions. Whole-program-AOT still submits eligible synchronous subsets at runtime and demand-compiles hot async computation; complete ahead-of-time application coverage is unimplemented.

Admission already validates direct-call target identity, closure exclusion, result/Task distinction, argument count and scalar parameter types in `typed_slot_interpreter.cpp`. The execution loop checks signature and argument types again. That is a confirmed structural repetition; its exclusive runtime cost and whether every late-materialized body shares the same immutable proof are not established. Dynamic callable identities, generations, instances, host results and indirect signatures still require runtime validation.

## Mature mechanisms and design implications

[V8 Sparkplug](https://v8.dev/blog/sparkplug) compiles already processed bytecode, keeps interpreter-compatible frames and uses shared builtins. This supports a canonical checked execution contract with shared semantic helpers rather than separately reconstructing function semantics. It does not show that VJ's current LLVM emission is cheap or that replacing it guarantees a gain.

[LLVM coroutine design](https://llvm.org/docs/Coroutines.html) provides explicit suspension, resumption and destruction boundaries. Any expansion of VJ compilation must preserve the scheduler's settlement owner and live-frame/root lifetimes; coroutine lowering alone does not choose VJ's Task or collector semantics.

## Next implementation decision and required evidence

Prioritize a bounded measurement of the common call boundary: selected-target/signature checks, slot-to-ABI argument conversion, active-root publication, activation allocation and return decoding. Tie counters to canonical checked function/instruction identities. Counts alone are not costs; collect exclusive thread CPU or controlled equivalent old/new results before selecting a replacement.

The candidate design is one immutable checked call plan consumed by the interpreter, native continuation and strategy backends. Direct calls can retain admission proofs; indirect calls retain runtime identity checks. A scheduler-owned action ABI must express continue, call, suspend, return and failure. A generated callback must never push or relocate the borrowed activation vector. Instead it publishes a call action, returns its borrow, and lets the scheduler choose the next compiled or interpreted activation.

Before implementation, prove complete call-plan admission for deferred bodies and forged ABI inputs; pin canonical program/type identities and ownership; define conversions, instance isolation, root publication, cancellation, cleanup and failure behavior. No checks may be removed merely because source typing usually rejects the corresponding input.

Acceptance must include malformed direct/indirect signatures, captured/shared locals, genuine pending Tasks, stale settlement, forced collection at call boundaries, independent instances, and rejection of invalid uncalled bodies before effects. Then compare frozen old/new products and Node through the unchanged 19-path and persisted-mutation contracts, across all five flags. Removing a transition or a check does not itself qualify a performance improvement.

Startup remains separate: this steady-running window cannot attribute cold-source checking, lowering or typed admission. Existing complete-static-checking semantics remain mandatory. Full AOT and compatible artifact startup also remain independent deliverables; current fixed-workload scores do not establish those implementation requirements.

## Failure correction, review and reproduction

The first 500,000-response acquisition passed workload checks but did not attach because the old detector required `vj-compiler`, while the selected product runs as `vj`. Its retained failed-attempt directory is excluded from the successful 1.5M-response total. The corrected harness accepts the recorded ordinary executable, verifies ancestry/process group and application/lane, cleans exceptional paths, and checks exact PID/executable in summaries. Review approves diagnostic reporting with symbol and request-window limitations.

[Archived scripts, raw compressed XML, workload reports, commands, review, identity and coverage manifests](../plan/evidence/cpp-current-extended-read-cpu-2026-10-03/README.md) (unavailable). Native trace bundles remain local. Decompress the XML exports to their original names to rerun each summary script. Reacquisition requires a fresh output directory and matching frozen source/product identities; the script fails rather than overwriting results.
