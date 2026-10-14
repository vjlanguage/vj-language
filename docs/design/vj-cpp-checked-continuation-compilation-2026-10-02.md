# C++ Checked Continuation Compilation

Date: 2026-10-02. Status: a partial compiled-continuation implementation is retained for its scoped long-run benefit. Complete async-native execution, general AOT acceptance, and the overall performance goal remain open. Rust and Cargo inputs are unchanged.

## Problem and architecture decision

The earlier 44 ms semantic / 75 ms generic-IR / 3.28–3.60x readiness quotation belongs to a historical product. The current source owner already consumes checked semantic decisions and lowers directly to checked CFG. The separate body-owner diagnostic reports 17.168 ms semantics (including 16.655 ms dependency admission), 6.183 ms CFG lowering and 4.082 ms typed preparation. These nested diagnostic timers are not parent-observed readiness and are not additive.

The remaining execution coverage defect was concrete: asynchronous functions were excluded from native admission as a whole, including their synchronous computation. The router executed 14,669,280 interpreted operations per 10,000-request diagnostic run under every backend. Opcode shares were not treated as CPU shares.

The selected boundary now compiles checked async computation against the scheduler's canonical activation. There is no second execution frame, source-name lookup, route-specific rewrite, alternate launch command, or reduced business workload. Direct/indirect task calls, globals, captures, shared cells, resume operations, return and suspension still use the common checked owner where not compiled. This is a partial execution boundary, not complete native async lowering.

## Mature mechanisms and their limits

[V8 Sparkplug](https://v8.dev/blog/sparkplug) uses inexpensive baseline compilation from already processed bytecode, interpreter-compatible frames, and shared builtins. Its direct machine-code emission avoids another optimizing IR pipeline. VJ adopts the shared-frame and inexpensive-first-tier principles, but this implementation still emits LLVM IR; it is not Sparkplug's compiler or an equally cheap emitter. Architecture-specific direct emission remains an unimplemented alternative.

[LLVM coroutine design](https://llvm.org/docs/Coroutines.html) separates entry, suspension, resumption and destruction around retained live state. VJ retains its existing checked task and root ownership rather than adopting LLVM coroutine object layouts. This candidate uses explicit CFG continuation lowering, not LLVM coroutine intrinsics.

## Implementation and invariants

- One program owns one continuation compiler and its code lifetime. Code generation is demand-driven after complete static checking, once a function reaches 64 actual entries. The threshold is generic, not derived from a benchmark route.
- Native code borrows canonical value/local slots, shared-cell identities and initialization maps synchronously. Cursor state records block, instruction, predecessor and entry state.
- Managed values remain in canonical slots before every allocating host call. The common host helper supplies the same root collection, arguments, source spans, result validation and errors to compiled and interpreted execution.
- The callback publishes the current cursor before root enumeration and catches C++ exceptions before they can cross generated code. It cannot push or relocate the borrowed activation stack.
- Phi inputs are all loaded before destinations are written. Known CFG branches connect directly to target phi blocks. Resume switches admit block entry, terminators and successors of common-owner operations; straight-line instructions share LLVM blocks.
- First-tier LLVM machine-code optimization is disabled explicitly. This avoids paying the default optimizing backend's cost for the baseline tier.
- Ordinary checked failure, settlement, suspension, cancellation and reclamation retain their common owner. This experiment does not establish complete compiled coverage of those behaviors.

Enabled build flags are `cpp-native-baseline`, `cpp-tiered-jit`, and `cpp-whole-program-aot`. The typed-slot and trace flags remain controls. The existing whole-program-AOT flag now still contains interpreted and demand-JIT async execution: these results must not be described as a pure AOT product or complete AOT coverage.

## Rejected experiments

1. Compute-only continuation regions reduced interpreted counts but made 6,631,414 router transitions per diagnostic 10,000 requests. Ten alternating ordinary-product pairs qualified 400,000 responses: throughput ratio 0.821265, CPU ratio 1.138462 and end RSS ratio 1.106561. Rejected.
2. Keeping host calls inside the compiled function cut router transitions to 278,826, using the common host helper. Ten pairs still produced throughput ratio 0.814492, CPU ratio 1.146154 and RSS ratio 1.148822. A three-pair 100,000-request extension improved throughput only 2.1% while retaining approximately 14.6% extra RSS. Rejected as the selected implementation.
3. Explicit low-cost code generation reduced the short-session regression but did not eliminate it: ten pairs produced throughput ratio 0.970609, CPU ratio 1.015504 and RSS ratio 1.048106. Rejected in favor of the direct-CFG refinement.

The fourth candidate combines inexpensive code generation with direct CFG edges and only valid recovery points. Its short-session result remains inconclusive; its long-session benefit is measured below. Earlier rejected source snapshots are evidence, not permanent production alternatives.

## Compilation-cost attribution

Two separate instrumented three-run experiments execute the unchanged 19-path application with 10,000 valid requests. Both compile 17 async functions, with opcode census disabled. The optimizing host-continuation candidate uses 219.568–223.497 ms thread CPU (median 220.143 ms). The final direct-CFG candidate uses 46.779–47.440 ms (median 46.991 ms), approximately 78.65% less. Wall medians are 221.067 and 47.697 ms.

This is diagnostic attribution, not a benchmark score. It identifies a substantial one-time compilation tax and explains why the long and short sessions behave differently. The individual contributions of backend policy and CFG simplification have not been separately timed. Remaining dispatch, host, allocation, scheduler and collection costs still require exclusive CPU attribution on this revision.

## Correctness qualification

All five frozen ReleaseFast products pass 55 ordinary-source checks, including invalid uncalled bodies rejected before effects, checked conversions, loops, captured shared locals, hot nested awaits and globals.

The native strategy component passes ASan/UBSan checks. Additional 65-invocation fixtures preserve one program across fresh schedulers to cross the hot threshold: parallel phi swap, true external-task pending/settlement/resumption, and collecting host calls with a retained string root. A throwing host verifies the generated-code exception boundary. A separate census proves compiled use: phi-swap program has 2 continuation calls and 12 compiled phi operations; suspended program has 65 suspensions and 6 continuation calls; collecting/throwing-host program has 3 continuation calls. All three have zero continuation compilation failures.

Sanitizers instrument the C++ component and helpers; generated LLVM machine instructions are not sanitizer-instrumented. These focused checks do not establish complete language/runtime semantics or all-platform safety.

## Frozen benchmark contract

macOS ARM64, Apple M4, LLVM 18.1.8, ReleaseFast. Source and build identities, environment and commands are retained in the evidence manifests. Each product retains `vj`, `vj-compiler`, `vj-server` and its adjacent ordinary `cpp-runtime/stdlib`. The final source manifest contains 7,309 inputs. No standard-library path override is used.

The ordinary `vj run` source lane uses the fixed populated public-read dataset, 19 paths, concurrency 16, source artifact cache disabled, body/header validation, and graceful child shutdown. Every measured valid response completes the real application work. Both the 10,000- and 100,000-request sessions include tier compilation in process CPU and elapsed workload measurement; no prepared execution or compilation exclusion is used. Cold source means a fresh process without a valid source artifact, not an OS page-cache flush. Warm artifact startup and peak memory are unmeasured.

Ten alternating old/new native pairs with a fresh Node control in each child qualify 400,000 responses for the short experiment and 4,000,000 responses for the long experiment. The long experiment initially ran three pairs and then seven additional pairs against identical frozen products. All ten pairs are retained, including noisy short-session observations; no outlier was discarded. Intervals are seeded paired-median bootstrap intervals, not confidence statements across machines or workloads.

### Final short-session comparison

| Metric | Baseline median | Candidate median | Paired candidate/baseline ratio | Paired bootstrap 95% interval |
| --- | ---: | ---: | ---: | --- |
| timeToReadyMs | 59.262042 | 62.416875 | 1.004518 | 0.970100–1.068908 |
| timeToAllPathsReadyMs | 67.758750 | 70.511063 | 1.002236 | 0.975449–1.055371 |
| throughputRequestsPerSecond | 11917.827504 | 11684.384570 | 0.994765 | 0.944271–1.014012 |
| cpuMsPerValidatedResponse | 0.131000 | 0.132000 | 1.003817 | 0.985392–1.057281 |
| rssBytes | 83845120.000000 | 87236608.000000 | 1.038984 | 1.032883–1.048353 |
| latencyMs.p95 | 2.650562 | 2.586292 | 0.960072 | 0.948748–1.024933 |

Startup, throughput, CPU and p95 intervals cross one. No improvement is claimed for these short-session metrics. End RSS increases approximately 3.9%.

### Final long-session comparison

| Metric | Baseline median | Candidate median | Paired candidate/baseline ratio | Paired bootstrap 95% interval |
| --- | ---: | ---: | ---: | --- |
| timeToReadyMs | 61.858812 | 61.517938 | 0.989846 | 0.974101–1.031273 |
| timeToAllPathsReadyMs | 69.766833 | 69.384125 | 0.989901 | 0.976018–1.027958 |
| throughputRequestsPerSecond | 12374.905329 | 12850.058415 | 1.038904 | 1.035107–1.042667 |
| cpuMsPerValidatedResponse | 0.110600 | 0.107350 | 0.971001 | 0.969259–0.972924 |
| rssBytes | 83845120.000000 | 87474176.000000 | 1.044289 | 1.035078–1.051788 |
| latencyMs.p95 | 2.578355 | 2.467334 | 0.957256 | 0.955817–0.960466 |

Throughput increases 3.89%, CPU per valid response falls 2.90%, and p95 falls 4.27%. End RSS increases 4.43%; readiness remains inconclusive. This scoped sustained-execution tradeoff is retained. It is not an overall startup breakthrough or proof of the largest remaining CPU root cause.

### Final five-build comparison against Node

| Build flag | Ready ratio | All-path ready ratio | Throughput ratio | p95 ratio | CPU/response ratio | End RSS ratio |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 0.9637 | 0.9357 | 0.8041 | 1.3849 | 1.6974 | 0.9085 |
| cpp-typed-slot-interpreter | 0.7741 | 0.7637 | 0.7319 | 1.5870 | 1.5895 | 0.4933 |
| cpp-tiered-jit | 0.9589 | 0.9307 | 0.7983 | 1.3905 | 1.8377 | 1.0642 |
| cpp-trace-jit | 0.9350 | 0.9170 | 0.7205 | 1.6225 | 1.6053 | 0.6743 |
| cpp-whole-program-aot | 0.9622 | 0.9430 | 0.8078 | 1.3622 | 1.6533 | 0.9402 |

These ten-round sweeps qualify 1,000,000 responses. Ratios are paired medians; smaller is better except throughput. Absolute values, per-run variation and intervals are in each strategy record and summary. The sampled public-read median/interval gates pass, but this does not close the overall goal: effective warm artifacts, peak memory, broader application correctness/workloads, other platforms and sustained results for the other four flags remain open.

### Final five-build absolute values and observed ranges

Values are medians followed by minimum–maximum across ten runs. RSS is end RSS in MiB, not peak memory. The paired ratio table above remains the comparison; ratios are not computed by dividing these independent medians.

| Build flag | Metric | VJ median (range) | Node median (range) |
| --- | --- | ---: | ---: |
| cpp-native-baseline | Ready ms | 58.614104 (56.422250–62.657084) | 61.003437 (59.455292–61.639458) |
| cpp-native-baseline | All-path ready ms | 63.747104 (61.316458–70.132125) | 68.269250 (66.533834–69.489791) |
| cpp-native-baseline | Requests/s | 12043.708952 (11482.239416–12101.050422) | 14958.425055 (14778.203185–15022.261113) |
| cpp-native-baseline | p95 ms | 2.509250 (2.497625–2.626834) | 1.818354 (1.804833–1.833250) |
| cpp-native-baseline | CPU ms/response | 0.129000 (0.129000–0.133000) | 0.076000 (0.075000–0.077000) |
| cpp-native-baseline | End RSS MiB | 83.476562 (82.703125–84.765625) | 92.523438 (88.765625–93.093750) |
| cpp-typed-slot-interpreter | Ready ms | 47.400792 (44.922625–51.533000) | 64.240833 (59.940750–69.105541) |
| cpp-typed-slot-interpreter | All-path ready ms | 52.273688 (49.619333–59.358125) | 71.093500 (67.108625–78.278083) |
| cpp-typed-slot-interpreter | Requests/s | 10910.147488 (9509.468340–11098.317723) | 14847.687820 (13969.154135–15116.728536) |
| cpp-typed-slot-interpreter | p95 ms | 2.914708 (2.870958–3.060584) | 1.830313 (1.808084–1.931334) |
| cpp-typed-slot-interpreter | CPU ms/response | 0.120000 (0.119000–0.130000) | 0.077000 (0.074000–0.081000) |
| cpp-typed-slot-interpreter | End RSS MiB | 45.500000 (45.359375–45.968750) | 92.632812 (88.500000–93.437500) |
| cpp-tiered-jit | Ready ms | 58.671438 (57.093625–65.656000) | 61.321021 (60.171583–69.003917) |
| cpp-tiered-jit | All-path ready ms | 63.677188 (62.296917–74.716250) | 68.930208 (67.393917–78.372584) |
| cpp-tiered-jit | Requests/s | 11689.439750 (10488.859982–12104.620238) | 14641.891794 (13761.454476–15051.241024) |
| cpp-tiered-jit | p95 ms | 2.569375 (2.502000–2.969083) | 1.844688 (1.813084–1.954833) |
| cpp-tiered-jit | CPU ms/response | 0.142000 (0.138000–0.153000) | 0.077500 (0.075000–0.082000) |
| cpp-tiered-jit | End RSS MiB | 94.523438 (93.796875–95.203125) | 88.710938 (88.062500–93.234375) |
| cpp-trace-jit | Ready ms | 58.312062 (57.001292–61.481041) | 61.265396 (59.738417–67.364750) |
| cpp-trace-jit | All-path ready ms | 63.163500 (61.992792–69.204375) | 68.655646 (66.807792–74.961916) |
| cpp-trace-jit | Requests/s | 10813.148577 (10366.153266–10930.805447) | 15008.803137 (13759.228077–15140.258415) |
| cpp-trace-jit | p95 ms | 2.943917 (2.916042–3.044292) | 1.808813 (1.794708–2.108500) |
| cpp-trace-jit | CPU ms/response | 0.121500 (0.120000–0.126000) | 0.076000 (0.075000–0.081000) |
| cpp-trace-jit | End RSS MiB | 61.515625 (61.156250–61.859375) | 91.273438 (88.796875–93.500000) |
| cpp-whole-program-aot | Ready ms | 58.703125 (57.443542–62.655416) | 60.514271 (59.604292–65.706875) |
| cpp-whole-program-aot | All-path ready ms | 63.992917 (62.788708–71.202583) | 67.578855 (66.915375–73.235125) |
| cpp-whole-program-aot | Requests/s | 12249.458852 (12038.473154–12303.779070) | 15147.864710 (14897.688249–15254.567265) |
| cpp-whole-program-aot | p95 ms | 2.462750 (2.442500–2.489917) | 1.801188 (1.791750–1.832958) |
| cpp-whole-program-aot | CPU ms/response | 0.124000 (0.124000–0.126000) | 0.075000 (0.074000–0.076000) |
| cpp-whole-program-aot | End RSS MiB | 83.898438 (83.406250–84.203125) | 88.960938 (88.437500–93.093750) |

## Evidence and reproduction

Evidence is archived under `docs/plan/evidence/cpp-checked-continuation-compilation-2026-10-02/`. Local executable bundles remain under `zig-out/performance/` at the stage names recorded there; binaries are excluded from the documentation archive. Source snapshots, input/resource hashes, build logs, qualification commands, raw runs, paired intervals, census files and instrumented attribution source are retained. Historical artifacts with incomplete resource provenance are not promoted into a completely frozen baseline claim.

From the matching working tree, use each stage's `build_five.py`, `qualify_sources.py`, `compare_five.py` and `summarize_five.py`. `controlled_native.py` reproduces ten short pairs. `controlled-native-long.py` produces the first three long pairs; `controlled-native-long-extend.py` requires those records and adds pairs 4–10. The scripts check frozen input/binary identities; resource manifests must also verify before and after runs. A source revision or workload change requires fresh qualification and scores.

## Refreshed running-only CPU attribution

Two separate 300,000-response ordinary-application runs qualify their bodies, headers and graceful lifecycle. Time Profiler records only running threads for a 12-second window; its scores are diagnostic and never replace the uninstrumented benchmarks. VJ has 16,881 samples and Node has 12,556.

| Process | Mutually exclusive subsystem classification | Sample weight share |
| --- | --- | ---: |
| VJ | database | 34.68% |
| VJ | checked_execution_scheduler | 25.70% |
| VJ | host_value_runtime | 20.91% |
| VJ | http_transport_dispatch | 9.99% |
| VJ | collector | 8.26% |
| VJ | compiler | 0.46% |
| Node | database | 61.23% |
| Node | language_runtime_or_js | 27.80% |
| Node | transport_native_services | 8.41% |
| Node | collector | 2.56% |

VJ's direct `execute_program_step` leaf is 2.02% of this sample window; the earlier different-revision diagnostic reported 9.11%. That is a coverage-direction observation, not a controlled per-request CPU reduction. The current VJ scheduler/execution plus host-value partitions total approximately 46.61%; collection adds 8.26%. Node's language/runtime/JS partition is 27.80%, with collection 2.56%. Different ownership classifiers prevent exact cross-language subtraction or a claim that these fractions measure the CPU gap.

Database work is substantial in both processes, and its sample share is higher in Node (61.23%) than VJ (34.68%). These shares cannot establish the database as the cause of VJ's remaining gap. Next split canonical call/root/value publication and allocation/collection costs before choosing a redesign.

Unknown leaf samples are 1,564/16,881 for VJ and 771/12,556 for Node. At least one unknown frame occurs in 6,019 VJ and 11,463 Node samples. Known-ancestor classification can therefore hide unsymbolized machine code; the `other` category is not a measure of this uncertainty. No exact function-level share or unique largest root cause is claimed.

## Next decision

Stop treating interpreted opcode volume as sufficient CPU evidence. Refresh running-only CPU attribution after this boundary change, identify exclusive cost in remaining scheduler/call/value/host paths, and compare ownership/data-flow designs before another runtime implementation change. In parallel, the remaining startup candidate is exclusive dependency graph parsing/checking and typed admission, rather than reinstating generic IR or bypassing complete static checking. No future speedup or completion percentage is assigned without equivalent measurements.
