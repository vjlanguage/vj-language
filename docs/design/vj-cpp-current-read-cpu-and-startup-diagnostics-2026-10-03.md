# Current C++ read CPU and startup diagnostics (2026-10-03)

## Status

Accepted diagnostic acquisition on the unchanged demand-loaded native-compiler products. This turn changes no production, Rust, Cargo, application or workload input. It adds 1,500,000 qualified public-read diagnostic responses and 1,600,000 qualified authenticated-write startup diagnostic responses. These 3,100,000 responses are separate from the preceding 6,200,000 comparative responses and 980,000 diagnostics. No new throughput improvement or whole-goal acceptance is claimed.

The current uninstrumented performance baseline remains [the native-compiler result](vj-cpp-native-codegen-results-2026-10-03.md): public reads cost 1.60–1.72x Node CPU/response and deliver 0.74–0.83x Node throughput; intermittent startup and short-load gate failures remain.

## Ordinary-path acquisition and measurement limits

The same Apple M4/macOS 27.0.1 environment, Node v24.14.1/Express application and guarded ReleaseFast products are used. Both stages verify 7,347 frozen non-Rust inputs, 15 binaries and 104 installed resources before/after acquisition. Exact commands and product identities are retained. Source artifacts are disabled; filesystem caches are not flushed.

For CPU profiling, native, AOT and Node each perform 500,000 public reads at concurrency 16 using populated-response-contract-v2, with GET /health, /api/posts and /api/metadata. Every measured body/header qualifies, no write is substituted for a read, and every child exits normally without forced shutdown. Each serial application has one attached 12-second Time Profiler recording with waiting-thread and context-switch sampling disabled. All recorders, workload drivers and XML exports exit 0.

The sampler attaches after PID observation and one second of delay. Startup, warmup and measured-load milestones are not synchronized to the CPU window. The number of valid responses inside that window is unknown. Sample weights are Running-thread CPU observations, not exact operation durations, cycles or per-response costs. They may exceed elapsed time because threads run concurrently. Do not multiply these shares by a different run's CPU/response, subtract VJ and Node shares as a performance-gap budget, or compare sample totals as work for identical window request counts.

Apple explains the sampling model in [Time Profiler](https://developer.apple.com/videos/play/wwdc2025/308/). Raw trace bundles stay in ignored local output; archived compressed CPU tables contain stack/weight rows, not captured process environments.

## CPU ownership observations

Categories select the nearest named owning subsystem from the leaf; collector/compiler ancestry has priority. Descendants belong to their selected owner; categories are mutually exclusive and sum to the full sample weight. Allocations inside a subsystem belong to that subsystem. The separate leaf table preserves allocation and syscall observations.

| Ownership category | Native | AOT | Node |
| --- | ---: | ---: | ---: |
| Database | 34.94% | 35.47% | 52.85% |
| Host/value runtime | 20.82% | 21.82% | — |
| Checked execution/scheduler | 16.67% | 16.46% | — |
| Generated/native strategy execution | 8.77% | 8.26% | — |
| HTTP transport/dispatch | 13.09% | 12.16% | — |
| Node transport/native services | — | — | 12.65% |
| Node language runtime/JS | — | — | 32.72% |
| Collector | 4.96% | 5.18% | 1.78% |
| Compiler | 0.76% | 0.65% | — |
| Other/unresolved owner | — | 0.01% | — |

| Acquisition | Native | AOT | Node |
| --- | ---: | ---: | ---: |
| Target PID | 25031 | 25199 | 25277 |
| Running samples | 17744 | 17747 | 12541 |
| Unknown leaf samples | 1342 | 1298 | 910 |
| Samples with any unknown frame | 6057 | 6108 | 11548 |

Native/AOT execution, values and GC together remain about 51% of sampled CPU, while compilation is below 1%. This supports investigating the common execution/value path as substantial current work; changing LLVM loading again is not supported as the primary sustained-runtime remedy. It does not prove which internal operation explains the Node gap. Node JS/GC and VJ execution/value ownership boundaries are not instruction-for-instruction equivalents.

### Function identity correction

Matching substrings across full demangled signatures can select a category from an argument type rather than the executing function. In particular, `StrategyCallExecutor::invoke` takes a `VjCppNativeProgramExecutionContext`; its type text previously matched `ProgramExecution` and attributed generated-code descendants to checked execution. This stage strips the anonymous-namespace prefix and parameter list before matching function identity. It also retains the original names and complete stacks.

The correction moves 1,556 ms (native) and 1,466 ms (AOT) from checked execution to strategy/native execution. It does not change sample totals or the approximately 51% combined language-execution/value/GC observation. Preliminary summaries and parser inputs are preserved; older historical classifications are not silently rewritten. Checked-execution percentages alone cannot be called interpreter-dispatch percentages.

The XML parser resolves IDs/references, checks each target PID, requires Running state and 1,000,000 ns weight per sample, and verifies conservation of category and operation weights. Unknown machine frames may still be assigned through a named ancestor; other/unresolved ownership does not measure symbol completeness. No complete backtrace is missing, but many generated-code/JS frames lack function identities. Unknown machine frames occur in 34.1–34.4% of VJ stacks and 92.1% of Node stacks. Compiler shares describe this attached window, not cold startup or all compilation.

### Coarse operation attribution

Nearest matched operation buckets include descendants and exclude work owned by a nearer matched operation; they are not exclusive function timings. For native/AOT, `call_product_runtime` buckets are 8.15/8.61%, `execute_program_step` 7.57/7.51%, and strategy/native entry 8.77/8.26%. In contrast, exclusive leaf samples in the product dispatcher are 1.07/1.30%; execute-step leaves are 2.03/1.88%, and strategy-invoke leaves 0.52/0.42%. A dispatcher-only rewrite is not established as the main remedy.

Source inspection also rejects the assumption of one fresh argument-vector allocation on every host/primitive/native call: `execute_host_instruction`, `execute_primitive_instruction` and direct calls reuse ProgramExecution-owned scratch vectors. Boxing/adaptation and result decoding still occur, but their exclusive cost is not isolated here. Existing valid-handle copies retain identity; deep aggregate copying is not a current explanation.

## Slow-startup replay

Trace and AOT each run four alternating Node pairs, 100,000 authenticated category-edit writes per process at concurrency 16. Body/header equivalence, persistence, full source checking and normal shutdown qualify all 1,600,000 responses. Existing C++ compiler/API tracing is enabled. Configured historical loader statistics variables produce no statistics in any VJ or Node child stderr.

| Strategy / round | External health ready (ms) | Listener relative to compiler trace (ms) | Semantic checking (ms) | CFG lowering (ms) | Typed setup (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| cpp-whole-program-aot / 1 | 53.807 | 33.052 | 17.614 | 6.432 | 4.066 |
| cpp-whole-program-aot / 2 | 71.351 | 46.303 | 22.450 | 7.814 | 4.485 |
| cpp-whole-program-aot / 3 | 59.301 | 35.801 | 21.126 | 6.353 | 4.051 |
| cpp-whole-program-aot / 4 | 53.118 | 31.489 | 17.329 | 6.240 | 3.995 |
| cpp-trace-jit / 1 | 54.024 | 33.550 | 17.554 | 6.134 | 3.948 |
| cpp-trace-jit / 2 | 70.675 | 46.978 | 24.092 | 7.654 | 4.452 |
| cpp-trace-jit / 3 | 51.103 | 31.148 | 17.060 | 6.161 | 4.040 |
| cpp-trace-jit / 4 | 49.119 | 31.421 | 17.303 | 6.245 | 4.062 |

VJ readiness is 49–71 ms; the earlier uninstrumented 213/251 ms delay is not reproduced. Those failed rounds remain unresolved. The external readiness clock and compiler-trace elapsed clock have different origins; their difference is not an exclusive pre-main measurement. Compiler tracing begins after process startup and flushes phase records; API logging also perturbs the process.

The archived Apple logging guide documents [historical DYLD_PRINT_STATISTICS](https://developer.apple.com/library/archive/documentation/DeveloperTools/Conceptual/DynamicLibraries/100-Articles/LoggingDynamicLoaderEvents.html). Current upstream [DyldProcessConfig.cpp](https://github.com/apple-oss-distributions/dyld/blob/main/dyld/DyldProcessConfig.cpp) lists logging controls without those statistics variables. That upstream observation does not identify the installed loader version. The actual missing output means this experiment has no loader timing evidence; it cannot call loader time zero or attribute the old tail to dyld.

## Design choices supported and still unproved

| Candidate mechanism | Mature reference | VJ fit and cost | Required evidence before implementation |
| --- | --- | --- | --- |
| Canonical typed internal call layout | [Go ABIInternal](https://go.dev/src/cmd/compile/abi-internal) | Go assigns typed arguments/results to registers/stack; VJ can study call adaptation across payload slots and host ABI. Existing scratch vectors already avoid repeated vector allocation. Suspension, GC roots, external callbacks and arena validation remain required | Count/classify actual crossings and exclusive adaptation/validation work; preserve reentrant scratch and lifetime contracts |
| Shared interpreted/compiled execution state | [V8 Sparkplug](https://v8.dev/blog/sparkplug) | VJ already shares canonical layouts; preserve that owner rather than adding a parallel native heap. Native-code identity remains incomplete in the sample | Attribute generated function/range owners, then compare common execution costs across the five strategies |
| Layout-directed aggregate access | [V8 hidden classes](https://v8.dev/docs/hidden-classes) | Study guarded shape/field layout specialization for checked VJ records; VJ uses generational handles and immutable updates, so raw V8 pointer rules are not transferable | Establish aggregate access/copy/validation cost and guards before changing representation |
| Cross-process startup phase correlation | Existing launcher and compiler trace boundaries | Add a common clock/process identity for spawn, launcher exec and compiler entry, with diagnostic-off behavior unaffected | Capture an actual slow launch; repeat without tracing after the owning fix |

Research narrows possible mechanisms; none of these unimplemented candidates counts as a speedup. No product change is selected solely because an operation is visible in this sample. First quantify the common call/value boundary and generated-code identities, then design the owner and validate correctness plus equivalent predecessor/new performance. The slow-launch capture remains a separate open requirement.

## Evidence and reproduction

- [Read CPU archive](../plan/evidence/cpp-native-read-cpu-diagnostic-2026-10-03/commands.json) (unavailable): scripts, recorder options, PID/tool results, qualified workload records, normalized and preliminary summaries, compressed XML exports and SHA-256 manifest.
- [Startup replay archive](../plan/evidence/cpp-startup-loader-diagnostic-2026-10-03/summary.json) (unavailable): every round/attempt/phase, exact environment, qualification and SHA-256 manifest.
- Product/input manifests identify the preceding native-compiler stage; external dependency identities retain its after-acquisition limitation. No new product binary or benchmark input was substituted.

The goal remains active. Ordinary hot artifacts, peak memory, broad parity, platform acceptance, AOT regression recovery and actual slow-launch causality remain incomplete. No commit or push is claimed.
