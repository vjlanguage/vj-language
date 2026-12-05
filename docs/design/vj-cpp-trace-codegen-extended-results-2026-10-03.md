# Extended C++ workload after trace compiler separation

## Status and product identity

Measured descriptive evidence for five frozen ReleaseFast products from
`cpp-trace-codegen-owner-2026-10-03`. These products include the preceding trace
provider split. This acquisition made no production or Rust/Cargo changes.
Source, binary and resource checks ran before and after all workloads: 7,334
inputs, 15 executables and 101 resources. Node is v24.14.1; environment and product
build records are retained. These are separate comparisons against paired Node
controls, not causal predecessor/new measurements.

After acquisition and identity postchecks completed, a preparatory pure compiler
admission refactor changed headers, one compiler include and CMake. That source
change has component evidence only; this performance score belongs to the frozen
preceding products. The native/tiered/AOT LLVM providers remain unimplemented.
See [their selected ownership design](vj-cpp-native-codegen-owner-2026-10-03.md).

## Equivalent acquisition

Each flag ran three alternating VJ/Node pairs of 100,000 authenticated category
edits at concurrency 16 with keep-alive: 3,000,000 measured valid responses.
Ordinary `vj run vjblog/api.vj` uses source-cache mode 0 and the selected product
marker. The driver checks every response body/header, mutation persistence and
normal child exit. All five driver runs exited zero; no child signal or forced
shutdown qualified. Input, dataset, requests, concurrency, provisioning, startup
path and exact commands are retained in the reports.

Source-cold means no application artifact reuse; the OS filesystem cache was not
flushed. End RSS is not peak memory. Each process's measured load lasts tens of
seconds, not a long soak. Three pairs have low statistical confidence and provide
no robust confidence interval. Do not estimate completion or universal acceptance.

## Absolute medians

Memory uses decimal MB. Each lane's median is calculated independently; a quotient
of these medians is not the median of paired ratios.

| Flag | Ready VJ / Node, ms | Valid responses/s VJ / Node | p95 VJ / Node, ms | CPU VJ / Node, ms/response | End RSS VJ / Node, MB |
| --- | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 58.872 / 68.142 | 3926 / 3539 | 4.794 / 7.867 | 0.326 / 0.252 | 88.326 / 116.933 |
| cpp-typed-slot-interpreter | 51.118 / 61.759 | 3759 / 3401 | 4.961 / 8.171 | 0.354 / 0.261 | 47.415 / 116.949 |
| cpp-tiered-jit | 57.702 / 61.176 | 3925 / 3449 | 4.787 / 8.117 | 0.329 / 0.259 | 110.739 / 116.720 |
| cpp-trace-jit | 51.494 / 61.124 | 2362 / 2254 | 6.387 / 9.110 | 0.362 / 0.259 | 47.448 / 117.031 |
| cpp-whole-program-aot | 62.914 / 60.657 | 2272 / 2112 | 7.668 / 9.640 | 0.333 / 0.263 | 88.523 / 116.490 |

## Retained variation

Each cell is the observed VJ/Node paired ratio minimum–maximum. Throughput must
be at least 0.5; time, CPU and memory must be at most 2. No metric offsets another.
All 90 observed per-pair metric checks pass in this batch. The small sample does
not establish stability beyond these processes.

| Flag | Ready | All-path ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 0.5738–1.0100 | 0.6879–0.8676 | 1.1054–1.1790 | 0.5834–0.6096 | 1.2032–1.2962 | 0.7522–0.7583 |
| cpp-typed-slot-interpreter | 0.5268–0.8277 | 0.6234–0.8174 | 1.0909–1.1851 | 0.5748–0.6110 | 1.3415–1.3712 | 0.4049–0.4056 |
| cpp-tiered-jit | 0.9125–0.9432 | 0.8199–0.8590 | 0.7568–1.7238 | 0.5219–1.4386 | 1.2478–1.2709 | 0.9411–0.9555 |
| cpp-trace-jit | 0.7979–0.8758 | 0.7830–0.8044 | 1.0294–1.0482 | 0.6823–1.2594 | 1.3951–1.4065 | 0.4044–0.4059 |
| cpp-whole-program-aot | 0.4270–1.0372 | 0.5275–0.9227 | 1.0383–1.2022 | 0.6371–0.9032 | 1.2430–1.2705 | 0.7567–0.7767 |

Paired CPU/response medians remain 1.2689–1.3955. Even the LLVM-free typed
interpreter has a 1.3544 paired median. Compiler dependency separation cannot
alone explain or remove this sustained gap. Native, tiered and AOT still execute
shared runtime/value/scheduling work. Prior request ownership evidence motivates
measuring those operations, rather than choosing another implementation language.

Adverse rounds remain visible: tiered round 1 reaches only 2,610.567 valid
responses/s versus Node's 3,449.253, and p95 is 1.4386 times its control. Trace
round 2 reaches p95 12.895 ms versus 10.239 ms, ratio 1.2594. AOT and Node both
have slow-load rounds. Similar whole-process CPU/response across fast and slow
rounds does not establish why wall time changes; scheduling, I/O and other waits
need attributable evidence before declaring an environmental cause.

Trace readiness is 48.768–52.258 ms. The old trace 300.286 ms and tiered 159.855 ms
readiness failures are not reproduced here. They remain failing historical
evidence; this batch neither identifies their complete cause nor erases them.

## Native admission preparation after measurement

The pure `is_aggregate_primitive` and `validate_aggregate_primitive` definitions
moved verbatim from `language_primitives.hpp` into `aggregate_admission.hpp`.
Borrow admission and the LLVM program compiler now include that pure boundary;
mutable primitive execution remains in the process runtime. No checking rule,
execution operation, flag or Rust input changed. This enables compiler migration
without importing the mutable heap into its analysis interface; no speedup is
claimed.

The standalone boundary target links no VJ runtime or LLVM and compile-checks
that ValueStore and ProgramStateLayout remain incomplete. It covers valid and
invalid operation shapes and borrow escape rejection. Four focused component
tests pass; all three native flag macros pass native_program.cpp syntax checks.
A focused ASan/UBSan boundary gate and direct dependency check are recorded in
`cpp-native-codegen-admission-2026-10-03`. These gates are not five-strategy product
runtime acceptance. An initial Make target lookup failed before CMake regeneration;
its logs are retained and subsequent configure/build/test succeeded.

The complete native provider design has read-only ownership approval. It pins
scalar code, shared sessions, installed/pending versions and continuations;
keeps canonical state/context checks in the process; and requires synchronized
publication/install transactions plus host exception containment. Installed
replacements must remain callable after temporary handles are destroyed.
Implementation, full correctness, first-compilation latency and comparative
performance qualification of that provider remain next work.

## Reproduction and archives

[Extended evidence](../plan/evidence/cpp-trace-codegen-extended-2026-10-03/SHA256SUMS.json) (unavailable)
retains each round, commands, helpers, frozen identities, environment, source
ownership audit and design review. Local frozen executables remain under
`zig-out/performance/cpp-trace-codegen-owner-2026-10-03`; do not overwrite them
with admission-refactor products and reuse the old scores.

[Admission evidence](../plan/evidence/cpp-native-codegen-admission-2026-10-03/SHA256SUMS.json) (unavailable)
retains before/after source snapshots, exact component/syntax/sanitizer commands,
failures and successful qualifications. No binaries or runtime databases are
archived. Both archives have verified SHA-256 manifests.

To reacquire, use a fresh stage and the recorded frozen products/resources and
matching source identities. `run_five.py` refuses stale output and unexpected
execution overrides. `summarize.py` authenticates products, source inputs and
qualified reports before deriving ratios. Current workspace admission changes
will intentionally fail the predecessor source-identity check. Restore matching
inputs only in an isolated checkout; do not reset active work. Source/build/test
mutations and profilers must not overlap measured workloads.

Warm artifacts, peak memory, long-soak behavior, broad application/semantic parity,
other platforms and unexplained historical startup failures remain open. The
overall goal stays active; no Rust fallback is selected.
