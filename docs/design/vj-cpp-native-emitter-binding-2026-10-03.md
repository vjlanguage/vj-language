# C++ Native Emission: Bind Target Identities Once

Status: implemented candidate with scoped native macOS ReleaseFast AOT qualification and measurements; other policies/platforms remain unqualified for this generation. Rust/Cargo and the continuation ABI are outside this change.

## Evidence and decision

The preceding component-provider generation's complete AOT application catalog contains 455 functions, 19,469 checked instructions and 444,228 machine instructions. That generation's separate ordinary-source diagnostics attribute native emission at a 32.574 ms median, versus provider loading at 1.967 ms. These are inclusive diagnostic costs, not additive formal startup components. External macOS sampling produced no call graph and redacted paths; it supports no internal CPU attribution.

Source establishes repeated static resolution: each emitted instruction looks up a string opcode; operands look up or construct register names; branch references and binds resolve local symbol names repeatedly. This does not establish their share of the 32.574 ms cost. The candidate removes that representational work in the owning emitter, then tests the complete application rather than forecasting a gain.

[V8 Sparkplug](https://v8.dev/blog/sparkplug) uses direct baseline emission. LLVM's [MC instruction model](https://releases.llvm.org/18.1.8/docs/CodeGenerator.html#the-mcinst-class) uses numeric instruction and register identities; [MCContext](https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-18.1.8/llvm/lib/MC/MCContext.cpp) owns symbols. Adopt those boundaries: a bounded typed operation/register catalog resolves against the selected LLVM target once, and local labels are owner-scoped symbol handles.

## Owners, invariants and failure

- One target-binding owner belongs to one catalog emission. Its LLVM metadata is borrowed only while the target objects remain alive. Numeric IDs are resolved from that LLVM version; never hard-code LLVM enum numbers.
- A single declared catalog defines operation names, architecture and operand arity. Validate all required operations/registers before emitting any function. Missing or incompatible target metadata fails admission; there is no fallback to the string emitter.
- Emission accepts typed operation/register identities and uses the bound numeric values. Preserve operand-count checking to detect compiler construction errors.
- MCContext owns every local symbol. Allocate its existing unique name once and pass a symbol handle for reference/bind operations. Do not change external function naming or publication identity.
- Keep the nine-argument continuation ABI, canonical frames, cursor state, initialization flags, roots, phi staging, callbacks, scratch-register use, unwind directives and opcode census unchanged.
- No global cache, new runtime selector, source-check deferral or prepared-only path. Binding lives inside the normal compilation owner.

## Qualification and measurements

Qualify required target operations and rejection behavior, existing compiled-continuation correctness tests and ordinary-source static/async/host contracts. Rebuild all five policies with explicit existing solution flags. Authenticate a fresh generation before acquiring any measurements.

Check the actual AOT application still admits all 455 functions and 19,469 checked instructions and emits the same 444,228 machine instructions. Retain output sizes and phase ranges even if they change. Run equivalent ordinary source/public-read and persisted-edit comparisons against Node, with instrumentation disabled for scores. Separate diagnostic attribution from scores and retain every pair/failed gate.

A controlled old/new ordinary startup cohort can estimate the mechanism's effect while using the same application/data/toolchain and disclosing binary identities. Historical non-interleaved scores cannot establish causality. Expected affected metric is native-emission/startup cost; no request-throughput or CPU gain is assigned in advance. If the candidate does not help, retain the negative evidence and investigate other emission or continuation-layout costs.

## Measured candidate, 2026-10-03

Evidence: [retained study](../plan/evidence/cpp-native-emitter-cost-study-2026-10-03/README.md) (unavailable). The ordinary source compiler uses the changed emitter; there is no prepared artifact lane. LLVM 18.1.8, AppleClang/libc++ ABI 1, ARM64 macOS, Node 24.14.1 and Express 5.2.1 are the measured environment.

Ten alternating old/new instrumented application pairs, with the same full catalog and 1,000 validated public-read responses per process, measured:

| Inclusive cost | Old median [min, max], ms | New median [min, max], ms |
| --- | --- | --- |
| Native emission | 31.383729 [31.028583, 32.558834] | 16.216896 [15.826375, 17.559000] |
| Object catalog generation | 41.575375 [40.396625, 44.040917] | 26.890417 [24.973834, 28.393750] |
| Runtime admission | 46.220605 [45.022125, 57.858334] | 31.555417 [29.470708, 33.252416] |

All 20 processes generated 455 functions, 19,469 checked instructions, 444,228 machine instructions and 1,848,960 object bytes, with 20,000 validated responses and normal shutdowns. Source deltas are the emitter, binding header and metadata test only; four product binaries differ. This confirms removable emitter representation cost. It does not assign the remaining emission cost to frame traffic or MC encoding. These scopes overlap and must not be summed.

A separate uninstrumented candidate/Node cohort used ten alternating pairs, 19 explicit routes, concurrency 16, 120,000 responses per process, source cache disabled and ordinary `vj run`. It retained 2,400,000 validated response bodies/headers and 20 normal exits. Independent reconstruction reproduced all 18 bootstrap intervals and all 60 individual metric gates passed.

| Metric | VJ median | Node median | Paired VJ/Node median | Ratio 95% bootstrap interval | Classification |
| --- | --- | --- | --- | --- | --- |
| timeToReadyMs (ms) | 76.053624 | 61.722687 | 1.150590 | [1.094480, 1.257192] | Pass |
| timeToAllPathsReadyMs (ms) | 81.062583 | 69.734041 | 1.085408 | [1.001640, 1.186519] | Pass |
| throughputRequestsPerSecond (responses/s) | 18469.210298 | 16219.669959 | 1.138846 | [1.107668, 1.158451] | Pass |
| latencyP95Ms (ms) | 1.711270 | 1.713959 | 0.997552 | [0.993828, 1.011303] | Pass |
| cpuMsPerValidatedResponse (ms/response) | 0.069500 | 0.063000 | 1.099662 | [1.091645, 1.127152] | Pass |
| rssBytesAtEnd (bytes) | 85278720.000000 | 114589696.000000 | 0.744460 | [0.742769, 0.746093] | Pass |

The ratio is the median of matched per-round ratios, not the quotient of the two marginal medians. Raw ranges, all rounds and failures are retained in the verification/report. End RSS is not peak RSS; startup CPU and warm-artifact startup are not measured here. Cold source does not mean a purged operating-system cache.

Complete application differential parity remains incomplete; these scores apply to the explicit populated 19-route contract only. They do not qualify other policies, platforms, profiles, workloads or the full goal. Earlier five-policy results describe the previous frozen generation and cannot be transferred to this one. Metadata tests validate ARM64/x86 identities and wrong-target rejection/retry, not x86 generated-code execution or operand-arity rejection fixtures. The standalone metadata test is not yet registered with CTest; its exact build/run commands are retained.

## Next architectural question

The complete catalog still expands 19,469 checked instructions into 444,228 machine instructions. Classify emission and runtime costs for value-frame loads/stores, initialization state, resume dispatch, cursor updates, service boundaries and object encoding before selecting another redesign. Compare liveness-aware frame publication and baseline register allocation from mature implementations against the continuation/GC ownership contract. Instruction expansion alone is not proof that every emitted instruction is redundant or that this is the largest whole-application bottleneck.
