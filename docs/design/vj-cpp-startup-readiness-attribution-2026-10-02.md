# C++ ordinary-source startup attribution

## Status and question

This is diagnostic evidence from unchanged frozen ReleaseFast products, not a
performance improvement or stable startup acceptance. No production input or
Rust/Cargo file changed during acquisition. The preceding extended write workload
retains tiered readiness at 159.855 ms versus Node 61.786 ms (2.5873x), and trace
readiness at 300.286 ms versus Node 98.361 ms (3.0529x). Those failures remain open.

The historical 75 ms generic-IR phase is absent from the current ordinary C++
source path. The present question is which work before and after the compiler's
startup trace accounts for readiness, especially the unexplained delayed rounds.
Optimizing the retired phase would not answer this question.

## Acquisition and qualification

The frozen owner is `zig-out/performance/cpp-database-writes-2026-10-02`.
Five strategies each ran five ordinary `vj run vjblog/api.vj` source rounds with
10,000 authenticated category edits at concurrency 16. All 250,000 responses
passed body/header and persistence checks; every child exited normally. Source
cache was disabled. Preparation profiling and startup tracing were enabled, so
these timings cannot replace uninstrumented Node comparisons.

Two strategies, trace and tiered, each supplied three Time Profiler plus dyld
Activity recordings from ordinary launcher creation through one validated health
response and normal shutdown. The owned process received SIGTERM after health
validation, before the recorder's time limit; exported target status is zero in
all six recordings. The profiler observes the ordinary launcher and compiler
under one PID across `exec`. Its acquisition delay is not product readiness.

A separate ordinary trace run qualified 10,000 additional writes with
`DYLD_PRINT_STATISTICS=1`. Product stderr was empty. Statistics are unavailable in
this environment; this does not establish zero dynamic-loader cost.

The offline validator checks actual trace milestones, finite durations, one PID,
expected event ordering, workload qualification, XML schemas/reference identity,
normal process termination and all frozen hashes: 7,328 source inputs, 15 binaries
and 100 resources. Preparation TSV rows have no PID/round identifier; association
with the five product rounds is serial row order only. Every row validates five
numeric fields and 455 copied/455 analyzed functions. It is weaker evidence than
an independently identified per-round event.

## Product trace boundaries and observed costs

Median durations in milliseconds:

| Strategy | Source parse | Complete semantic analysis | Checked CFG | Typed program setup | Host services | Trace-relative listener elapsed | External health readiness range |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Native | 0.731 | 16.364 | 5.872 | 3.918 | 1.920 | 29.914 | 57.023–69.390 |
| Typed interpreter | 0.793 | 16.812 | 6.141 | 3.958 | 1.831 | 30.561 | 50.027–53.279 |
| Tiered | 0.741 | 16.868 | 6.233 | 4.142 | 1.879 | 31.043 | 57.443–62.287 |
| Trace | 0.747 | 16.937 | 6.309 | 4.168 | 1.863 | 31.150 | 57.412–64.436 |
| Whole-program AOT | 0.768 | 17.247 | 6.253 | 4.110 | 1.994 | 31.431 | 57.648–62.776 |

`source.interface-prepare` takes 15.866–16.713 ms at the strategy medians and
is nested inside complete semantic analysis; the two values must not be added.
Preparation's copy/validation and root-analysis subscopes are similarly nested
inside typed setup. Root analysis is approximately 2.0–2.3 ms, which does not
justify treating it as the explanation for the delayed startup rounds.

`StartupTrace` begins inside compiler `main`, after CLI setup, rather than at
process creation. `listener.ready` is successful transport bind, not a validated
HTTP response. External health measurements include different milestones and
clock epochs. Their numerical difference is not an exclusive cost attribution.
`cpp.scheduler-drive` spans the application's lifetime; compilations after bind
must not be counted wholesale as startup work. None of these 25 instrumented
rounds reproduces the preceding 160–300 ms outliers. Their absence does not
invalidate the earlier failures or establish startup stability.

## CPU and dyld evidence

Running-only weighted CPU samples are partitioned once into stacks containing
`dyld4::prepare`, other nonempty stacks, and empty stacks. The last category is
retained; partial symbol resolution also limits the interpretation of nonempty
stacks. Approximate 1 ms sampling and only three records per strategy give coarse
diagnostic evidence, not a per-request CPU score.

| Strategy / round | All Running samples (ms) | Stacks containing dyld prepare (ms) | Empty stacks (ms) | Launcher launch interval (ms) | Compiler launch interval (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Trace / 1 | 59 | 25 | 0 | 4.894 | 21.176 |
| Trace / 2 | 60 | 25 | 3 | 4.725 | 20.004 |
| Trace / 3 | 61 | 25 | 2 | 5.065 | 21.795 |
| Tiered / 1 | 70 | 26 | 2 | 4.662 | 21.267 |
| Tiered / 2 | 69 | 29 | 1 | 5.952 | 23.506 |
| Tiered / 3 | 62 | 24 | 1 | 4.592 | 19.164 |

Each recording contains two nonoverlapping level-one `Launch Executable`
intervals. Nested map, fixup, initializer and symbol events are not added to them.
`dyld4::start` occurs beneath application stacks and is not by itself evidence
that all descendant application execution belongs to the loader. Symbol-trie
lookup and weak-symbol fixups occur in loader stacks. This identifies a candidate
outside the present product trace, not its normal unobserved cost. The dyld
observer's overhead is unquantified, and the samples cover health handling and
shutdown as well as pre-ready execution.

`otool -L` confirms direct LLVM dependencies in native, tiered, trace and AOT
compiler products; the typed interpreter and all five launchers have no direct
LLVM dependency. The legacy core already separates its LLVM backend. Therefore
this finding concerns the selected C++ backend build boundary, not every product
or the old core. A single LLVM image-map duration is not the library's total
binding/initialization cost. The typed interpreter's lower external readiness is
a useful comparison, but differences in selected execution strategies prevent
it from serving as a controlled LLVM-loading experiment.

## Mature mechanisms and design comparison

[V8's preparsing design](https://v8.dev/blog/preparser) separates language
validation and scope metadata from demand-driven executable materialization,
and avoids repeated nested-function analysis. VJ can borrow that separation,
while retaining its stronger requirement to completely check all statically
imported function bodies before effects. Deferring checking would change the
accepted language contract. In this workload, delaying all CFG work could at
most remove its currently observed approximately 6 ms phase, before accounting
for first-call materialization and metadata costs; it cannot explain a 300 ms
readiness sample by itself.

[LLVM ORC](https://llvm.org/docs/ORCv2.html) provides materialization, symbol
sessions and resource ownership for native code. Demand-driven code generation
and native-code lifetime ownership are useful mechanisms, but lazy JIT work does
not make an eagerly linked LLVM image disappear from process startup.
[Apple's launch guidance](https://developer.apple.com/documentation/xcode/reducing-your-app-s-launch-time)
supports inspecting dependency loading before application code. It supplies a
mechanism to investigate, not a measured VJ improvement.

| Candidate | Owning change | Expected metric and evidence | Decision |
| --- | --- | --- | --- |
| Keep direct LLVM dependency; further defer JIT jobs | Native materialization scheduling | First-call/compilation CPU; no evidence it removes pre-main loading | Insufficient for the loader candidate |
| Separate the selected C++ LLVM compiler into a loadable native-code owner | Product build and compiler lifetime boundary | Ordinary startup before first compilation; direct dependency and observed loader stacks justify a controlled experiment | Preferred experiment; benefit unmeasured |
| Replace LLVM with a smaller baseline emitter | Code generation and target support | Could reduce compiler footprint and first-call work; parity/platform costs remain unknown | Defer until loading versus compilation costs are separated |
| Demand-materialize checked execution data | Checked-program and execution-image ownership | Could reduce the observed CFG/setup work; must measure shifted first-response cost | Secondary candidate; not the explanation for current outliers |

The preferred experiment must use the normal product command, retain the same
checked program and strategy, and change only backend dependency ownership.
Before production implementation, define one owner for the backend library,
compiler worker, code session, compiled functions, callbacks and retirement.
The library must outlive workers and all compiled-code handles; cancellation
and shutdown must drain users before unload. Errors must surface through the
existing product boundary, with no silent fallback, duplicate legacy backend,
benchmark selector or deferred semantic checking. Existing opaque native-code
facades are a starting point to inspect, not proof that the boundary is complete.
No such separation has been implemented or scored in this checkpoint.

The earlier delayed rounds still require scheduling/wait evidence spanning
process creation, compilation, application initialization and validated health.
If loading does not account for them, continue through waits, I/O and health
polling rather than attributing the remainder to environmental noise.

## Evidence, reproduction and remaining acceptance

The archive is `docs/plan/evidence/cpp-startup-readiness-attribution-2026-10-02`.
`SHA256SUMS.json` covers exported CPU/dyld XML, sanitized process metadata,
commands, validated reports, preparation TSV, source/build/resource identities,
helpers and the conservative summary. Raw Instruments bundles, TOCs containing
private environment data, runtime database copies and failed acquisitions remain
local and are excluded. The helper files preserve their acquisition versions;
the offline validator supplies the additional milestone checks described above.

From the repository root, inspect `commands.json` and the recorded controlled
environment. Acquisition requires the matching frozen products and an unused
stage; do not rerun into an existing evidence directory. The profiling helper's
runtime fixture sources must still exist. `launch_profile.py` takes a fresh
launch-directory argument. Export requires completed recordings; do not parse an
XML file while its export process is still running. The offline validator does
not launch workloads:

```sh
python3 zig-out/performance/cpp-startup-readiness-attribution-2026-10-02/summarize.py
```

The benchmark's cold-cache label means source-product artifact reuse is disabled;
it does not assert a flushed macOS filesystem cache. No Node score is generated
by this attribution acquisition. The preceding paired benchmark remains the
performance baseline, including every failing startup sample. Stable startup,
normal-loader cost, warm-artifact behavior, peak memory, long-soak behavior,
broad language/application parity and other platforms remain open.
