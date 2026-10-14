# VJ Execution Bottleneck: Solution Review

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-29
Status: Comparative design review; no backend or value ABI is selected by this review. The latest B status is maintained in the execution-stage report; historical figures below are labeled as checkpoints.
Scope: Choose the next architecture experiment for the measured request CPU gap while preserving ordinary `vj run app.vj` semantics.

## Finding

The CPU gap is not caused by choosing Rust instead of C++: changing the engine implementation language did not materially change the measured throughput. Historical checkpoints in the evidence table below measured 2.219x. The 2.027x block-loop result used 16 routes; the later 1.920x control and both route-index treatments used only three routes. Those samples are not comparable across workload sizes, so they do not establish cross-window instability or replace the 16-route score. The route index was removed because its repeated three-route delta was small and overlapped its same-window control. A profile of the B binary found `run_frame_until_suspend` at 4.88% self and 17.31% inclusive sample weight; host services accounted for 20.75%, with SQLite workers at 22.30% combined. Those shares overlap and are diagnostic, not exclusive cost attribution. This supports dispatch as one real cost while showing that runtime, host, and database work all remain in the execution path. Allocation and `RuntimeValue` clone/drop remain visible. The profile does not establish any one layer as the sole root cause. The matched 16-route replay is recorded in the stage report: 2.033x CPU per response (95% CI 1.994–2.060), consistent with the two previous 16-route windows. The apparent 1.920x change came from a different three-route workload and is not evidence of cross-window drift.

The best next architecture experiment is a low-latency native baseline compiler from the existing fully checked typed CFG, with scalar values kept unboxed and complex runtime behavior delegated to explicit helpers. Cranelift is a candidate backend for this experiment, not yet the chosen permanent backend. A new copyable value ABI and tracing heap should be evaluated as a separate, evidence-gated design decision; combining both changes immediately would make a win or regression hard to explain. Do not start with a multi-tier optimizing JIT, a trace JIT, or an AOT-only source runner.

This review does not claim a performance gain. Acceptance requires ordinary-path semantic and benchmark evidence.

The active variant matrix, build-identity requirements, stage-0 reference, and
per-solution performance records are maintained in the
[execution solution benchmark stages](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md).

## Evidence boundary

| Claim | Evidence | Limit |
| --- | --- | --- |
| Prior B route-slice checkpoint CPU | 20 interleaved 16-route pairs, 0.161 ms VJ versus 0.072 ms Node per validated response; 2.219 ratio, 95% CI 2.192–2.243 | Superseded by two block-local-dispatch treatment sweeps; see the current stage report |
| Earlier B category-route CPU | Ten paired `/api/categories` runs, 0.142 ms VJ versus 0.060 ms Node per validated response; 2.367 ratio, 95% CI 2.347–2.407 | Earlier binary and one route; not the latest 16-route score |
| VJ repeatedly spends main-thread time in the interpreter | Profile of the earlier category-route binary during 250,000 validated responses; `run_frame_until_suspend` appeared on 1,965/3,422 main-thread stacks (57.4%) | Sampled inclusive stacks, not exclusive CPU share; binary differs from latest paired score |
| Interpreter and value/frame overhead are credible targets | Captured stacks include CFG dispatch, task transitions, `RuntimeValue` clone/drop, allocation, and call/frame paths | Their exclusive contributions and interactions remain unisolated |
| Replacing C++ with Rust did not materially change observed throughput | Historical comparison across host implementations | Not a controlled paired A/B; it does not quantify a language effect |
| Cold-source startup currently fails the goal | Not established | On the qualified 16-route slice, first-health readiness is faster than Node; whole-app, first business result, and warm-artifact startup are Unknown |

Using the latest qualified 16-route medians, CPU must fall from 0.161 ms to at most 0.144 ms per valid response to meet the initial 2x ceiling. That is a 10.6% reduction in total CPU; it is a threshold calculation, not a forecast. Startup remains a separate acceptance axis because code generation may consume its measured headroom.

## Mature mechanisms and fit

| Implementation and primary source | Mechanism | Why it exists | Cost and fit for VJ |
| --- | --- | --- | --- |
| V8 [Ignition](https://v8.dev/blog/ignition-interpreter), [Sparkplug](https://v8.dev/blog/sparkplug), [Maglev](https://v8.dev/blog/maglev) | Interpreter, fast baseline compilation, then optimizing compilation | Keep initial execution quick while removing repeated dispatch from hot code | Strong precedent for baseline-first. VJ already has typed CFG, so lower it directly. A full tier stack adds profiling, deoptimization, code metadata, and maintenance before a baseline has been measured. |
| Go [compiler pipeline](https://go.dev/src/cmd/compile/README) and [SSA backend](https://go.dev/src/cmd/compile/internal/ssa/README) | Typed SSA lowered through machine operations and register allocation | Carry resolved type/control-flow facts into native instructions; make pointer liveness explicit | Directly relevant to typed CFG and liveness. Go AOT does not prove recompiling all source on cold `vj run` is cheap. |
| Rust [MIR](https://rustc-dev-guide.rust-lang.org/mir/index.html) and [backend guide](https://rustc-dev-guide.rust-lang.org/backend/backend-agnostic.html) | Validated typed CFG-like MIR with backend separation | Keep checking independent of machine-code emission | Supports a narrow backend boundary. Multiple experimental backends must not become permanent product paths without evidence. |
| Swift [compiler pipeline](https://www.swift.org/documentation/swift-compiler/) and [SIL](https://github.com/swiftlang/swift/blob/main/docs/SIL/SIL.md) | Typed, ownership-aware SSA and staged lowering | Make high-level semantics and ownership explicit before machine code | Useful for value and async-frame contracts, not a drop-in dynamic-value model. |
| LLVM [ORC JIT](https://llvm.org/docs/ORCv2.html) | Eager/lazy materialization, concurrent compilation, resource tracking | Incremental compilation and managed code lifetime | Viable fallback if Cranelift fails quality/platform gates. LLVM integration and lazy first-call delay may hurt startup/first response. |
| .NET [tiered compilation](https://learn.microsoft.com/en-us/dotnet/core/runtime-config/compilation) and HotSpot [compilation model](https://openjdk.org/projects/leyden/slides/leyden-jvmls-2023-08-08.pdf) | Quick first code, later optimized tiers and profile feedback | Balance startup and sustained hot-code performance | Defer until baseline native execution proves insufficient; tiers add invalidation, profiling, transition, and async metadata state. |
| CPython [PEP 659](https://peps.python.org/pep-0659/) | Adaptive specialization, inline caches, quickening, superinstructions | Reduce dynamic lookup and dispatch with reversible specializations | Useful interpreter control experiment. VJ's checker already knows many operand types, so runtime guards can duplicate facts and cannot eliminate dispatch. |
| LuaJIT [overview](https://luajit.org/luajit.html) and [runtime controls](https://luajit.org/running.html) | Fast interpreter plus trace compiler, guards, side traces | Compile hot loops without compiling all code | Poor first fit for async, host-boundary-heavy handlers; recorder, exits, and deoptimization add complexity. Current evidence does not identify stable numeric loops as the dominant cost. |
| Zig [language/compiler overview](https://ziglang.org/learn/overview/) | Explicit compile/build model and native code generation | Control targets and compilation | Compiler implementation language does not remove per-CFG-op interpretation. Do not pick Zig, Rust, or C++ as a performance fix by itself. |

The transferable idea is to preserve checked semantic facts into an execution representation that avoids repeating general-purpose dispatch, while defining ownership, safepoints, async suspension, and code lifetime precisely.

## Feasible options

### A. Compile typed CFG to a fast native baseline

Lower checked CFG operations and terminators to native code. Keep statically known scalars in registers/stack slots. Delegate dynamic properties, allocation, JSON, host calls, errors, and task transitions to explicit runtime helpers. Compile the async state machine from existing suspend/resume CFG; do not leave hot async handlers interpreter-only. Keep the single scheduler owner constant in the first experiment.

**Advantages:** attacks observed per-operation dispatch; reuses resolved identities, types, CFG blocks, and liveness; can support source JIT and later validated artifacts.

**Costs and risks:** code generation/linking add source-cold startup and memory; ABI, source locations, errors, async continuation layout, GC roots, and executable-code lifetime become correctness-critical. Boxed `RuntimeValue` traffic may remain a significant cost.

**Assessment:** best first architecture experiment. Evaluate Cranelift first because it is JIT-oriented and integrates naturally with the Rust replacement; compare LLVM ORC if code quality, coverage, or platform support fails. Choose only from end-to-end gates.

### B. Rework the interpreter with typed slots and fused/specialized operations

Use CFG types/liveness to store scalar locals without `RuntimeValue`, reduce frame allocation, and fuse common operations. PEP 659 informs reversible specialization for genuinely dynamic operations.

**Advantages:** avoids executable-memory and codegen startup costs; can isolate value-representation costs.

**Costs and risks:** still dispatches unless fusion is broad; specialization may redo static checking; a new interpreter instruction/slot model can become a second architecture to maintain.

**Assessment:** bounded control experiment only. It is not the lead answer to a profile dominated by interpreter execution.

The current Rust B implementation uses dense typed local/value slots and
liveness-proven ownership transfer for eligible call arguments. Its latest
qualified 16-route, 20-pair result is 2.219x Node CPU per valid response (95% CI
2.192–2.243), so it does not meet the 2x CPU gate. Full measurements and the
binary identity are recorded in the
[execution solution benchmark stages](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md).

A fresh eight-second `sample` capture of the same feature during 500,000
validated `/api/categories` responses found 1,262 of 3,406 main-thread
top-of-stack samples in `Interpreter::run_frame_until_suspend` (37.1%). The
same mutually exclusive top-frame aggregation recorded 275 allocator, 223
`RuntimeValue::clone`, 207 free-path, and 170 `RuntimeValue` drop-glue samples.
This is diagnostic evidence from one sampled window, not an exclusive
whole-process profile or a speed result. It confirms that native lowering must
remove repeated interpreter dispatch on this real async route; a prototype
that only compiles arithmetic functions cannot explain or close the measured
request gap. Detailed raw artifacts, hashes, and limits are in the
[solution-stage record](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md) (retained section unavailable: `variant-b-current-build-cpu-profile-diagnostic-only`).

### C. Tiered interpreter, baseline, and optimizing JIT

Start interpreted, collect call/loop feedback, compile baseline code, then optimize hot functions and deoptimize when assumptions fail.

**Advantages:** keeps initial execution cheap and spends optimization effort on long-lived hot code; proven in V8, HotSpot, and .NET.

**Costs and risks:** profile state, compilation scheduling, invalidation, deoptimization maps, OSR, debug metadata, async frame migration, and GC maps. No evidence yet says a baseline misses the target.

**Assessment:** defer until a baseline is correct and measured.

### D. Trace JIT

Record repeated paths and compile guarded traces with side exits, following LuaJIT.

**Advantages:** can excel on stable loops while compiling only hot paths.

**Costs and risks:** recording and guards are difficult across calls, exceptions, host calls, and async suspension; exits return to the interpreter. Current evidence points to generic interpretation/allocation across request handlers, not a dominant numeric loop.

**Assessment:** unsupported by current workload evidence.

### E. Whole-program AOT or mandatory prebuilt artifacts

Compile before deployment/install, then start a native artifact.

**Advantages:** removes compilation from process startup and supports conventional static code generation and packaging.

**Costs and risks:** changes the source-run contract if mandatory and cannot count as cold-source performance. Artifact reproducibility, compatibility, and diagnostics also need design.

**Assessment:** consider as a separately measured deployment path after backend stabilization; it does not replace cold `vj run app.vj` acceptance.

### Separate decision: value and heap ABI

Allocator frames and `RuntimeValue` clone/drop are visible in profiles, but their exclusive contribution to 2.34x is unknown. A copyable tagged handle and precise tracing heap could reduce reference-count traffic and support native roots, while adding root maps, safepoint rules, handle validation, collection pauses, and an ownership contract. Evaluate this independently: first test whether baseline native code can use the current runtime ABI correctly, then measure residual value/allocator cost before selecting a collector. A GC conversion is not automatically faster or safer.

## Recommendation and decision sequence

1. Freeze the benchmark contract. Keep the 16-route response-contract workload for CPU/throughput and `/api/categories` for focused attribution. Continue validating status, body, required headers, and execution path. Add full-app and ordinary warm-artifact gates separately; until measured, they remain Unknown.
2. Specify native-baseline coverage before implementation: every CFG operation, call ABI, errors/spans, closures, module init, host calls, async resume, cancellation, roots/safepoints, and code lifetime. Unsupported operations must be compile diagnostics, never silent interpreter fallback.
3. Compare Cranelift and LLVM ORC with end-to-end measurements: compile/link time, first health and first business response, throughput, p95, CPU/valid response, peak/steady RSS, code size, and platform/build complexity. Cold-source timing is mandatory; artifact timing is separate.
4. Implement one ordinary product path for the representative async workload. Preserve full static checking before effects and execute hot VJBlog handlers through that backend. Keep scheduler ownership unchanged for this experiment.
5. Validate semantics and differential route responses before uninstrumented, interleaved performance trials. Profiles remain diagnostic, not acceptance timing.
6. Decide value ABI from residual evidence. If host and SQLite become dominant after interpreter removal, investigate those owning boundaries. Add a tier only if workload data justifies it.
7. Delete replaced production execution paths only after semantic, full-workload, and artifact gates pass. No permanent benchmark-selected runtime.

## Acceptance and stop conditions

Report absolute values, paired variability/confidence intervals, and VJ/Node ratios. CPU and memory must be at most 2x Node; throughput at least half; startup, first valid business response, and p95 remain separate gates. Count a request only after response validation. A faster health probe cannot stand in for first business output.

Cold-source and artifact-warm modes are distinct. Both use their normal product runner and document when code is compiled. No benchmark-only prepared route, cache, skipped checker, or hidden runner is acceptable. Do not claim completion from a prototype, microbenchmark, one route, or a favorable metric. If native code reduces interpreter samples but total CPU misses the gate, profile the same ordinary workload and follow the newly dominant measured owner.

## References

- [V8 Ignition](https://v8.dev/blog/ignition-interpreter), [Sparkplug](https://v8.dev/blog/sparkplug), [Maglev](https://v8.dev/blog/maglev)
- [Go compiler pipeline](https://go.dev/src/cmd/compile/README), [Go SSA backend](https://go.dev/src/cmd/compile/internal/ssa/README)
- [Rust MIR](https://rustc-dev-guide.rust-lang.org/mir/index.html), [backend abstraction](https://rustc-dev-guide.rust-lang.org/backend/backend-agnostic.html)
- [Swift compiler](https://www.swift.org/documentation/swift-compiler/), [SIL](https://github.com/swiftlang/swift/blob/main/docs/SIL/SIL.md)
- [LLVM ORCv2](https://llvm.org/docs/ORCv2.html)
- [.NET tiered compilation](https://learn.microsoft.com/en-us/dotnet/core/runtime-config/compilation)
- [OpenJDK compilation slides](https://openjdk.org/projects/leyden/slides/leyden-jvmls-2023-08-08.pdf)
- [CPython PEP 659](https://peps.python.org/pep-0659/)
- [LuaJIT overview](https://luajit.org/luajit.html), [runtime controls](https://luajit.org/running.html)
- [Zig language/compiler overview](https://ziglang.org/learn/overview/)
