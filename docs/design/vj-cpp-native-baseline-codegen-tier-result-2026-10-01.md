# C++ native baseline code generation tier: verified stage result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented with a measured compilation/runtime tradeoff. Full goal
incomplete. C++ only; all five flags remain separate products.

## Confirmed root cause and implementation

Native baseline's program-scoped LLJIT accepted LLVM's default optimizing
machine-code tier. Request-period sampling captures active LLVM work on the
async compiler thread; longer diagnostic sessions amortize that fixed work.
The explicit baseline session now selects CodeGenOptLevel::None. Tiered and AOT
retain their existing optimization policies. This is a baseline-owner decision,
not a benchmark switch. Checked CFG validation, verifier, callable identity,
root publication, host failure handling, and source checking remain required.

The role separation follows [V8 Sparkplug](https://v8.dev/blog/sparkplug), whose
baseline compiler prioritizes compilation speed before optimizing tiers.
VJ still uses LLVM IR and portable LLVM code generation; this is not an
implementation of Sparkplug's direct machine emitter.

[Architecture and ownership decision](vj-cpp-native-baseline-codegen-tier-decision-2026-10-01.md).
[Sampling attribution and qualification](../plan/evidence/cpp-runtime-cpu-attribution-2026-10-01.json).
Sampling is diagnostic only and is not used to claim the performance gain.

## Controlled ordinary before/after comparisons

Both comparisons use alternating retained before/after products, ten pairs,
ordinary cold-source `vj run`, 19 fixed populated public-read paths, c16, and no
sampling, traces, cache override, or prepared path. Complete source checking is
retained. Filesystem caches are not flushed. All measured responses pass status,
body, and required-header validation. The initial compilation work that occurs
during request execution remains included in CPU totals.

| Workload per process | Metric | Before median | After median | Paired after/before | 95% paired interval |
| --- | --- | ---: | ---: | ---: | --- |
| 10,000 responses | CPU ms/response | 0.2445 | 0.1530 | 0.6237 | 0.6129–0.6511 |
| 10,000 responses | Responses/s | 9391.274 | 10009.788 | 1.0692 | 1.0206–1.0924 |
| 10,000 responses | p95 ms | 3.284 | 3.103 | 0.9426 | 0.8998–0.9696 |
| 10,000 responses | Ready ms | 87.973 | 88.218 | 1.0028 | 0.9731–1.0361 |
| 100,000 responses | CPU ms/response | 0.1383 | 0.1289 | 0.9331 | 0.9261–0.9354 |
| 100,000 responses | Responses/s | 10764.802 | 10264.854 | 0.9532 | 0.9479–0.9591 |
| 100,000 responses | p95 ms | 2.915 | 3.078 | 1.0575 | 1.0487–1.0608 |
| 100,000 responses | Ready ms | 94.590 | 94.556 | 0.9950 | 0.9724–1.0207 |

Short-load CPU falls approximately 37.6%, throughput increases approximately
6.9%, and p95 improves approximately 5.7%. Long-load CPU falls approximately
6.7%, but throughput declines approximately 4.7% and p95 increases approximately
5.7%. Startup intervals cross one; no startup improvement is established.
RSS paired ratios are 0.9169 short and 0.9068 long.

The longer-load regression is material and is explicitly retained as a
baseline-tier tradeoff, not a universal runtime optimization. Fast initial
code generation and optimized long-session execution need distinct tier owners.
The existing tiered implementation has not gained these baseline savings;
its compilation policy remains a next investigation rather than an implied fix.
This result does not establish an optimal final execution architecture.

[Short observations, absolute values, and variation](../plan/evidence/cpp-native-codegen-tier-short-ab-2026-10-01.json).
[Long observations, absolute values, and variation](../plan/evidence/cpp-native-codegen-tier-long-ab-2026-10-01.json).
The comparisons validate 200,000 and 2,000,000 responses respectively. No Node
comparison at 100,000 responses was run in this stage; its Node-relative long
load gates remain unknown. Short-load Node scores cannot substitute for them.

## Correctness acceptance

All five guarded ReleaseFast product builds pass. Six ordinary callable/import
fixtures per flag pass, 30/30. Scoped C++ implementation and test reviews approve
the final code. The native Debug suite passes 34/34 with assertions enabled.
The managed-root indirect-call test runs through both standalone default
compilation and the fast JIT session. It checks publication and tagged return
ABI; it does not perform heap collection within that specific test.

[Assertion test log](../plan/evidence/cpp-native-codegen-tier-assertion-acceptance-2026-10-01.json).
[Ordinary five-product fixtures](../plan/evidence/cpp-native-codegen-tier-five-correctness-2026-10-01.json).
CMake uses matched Apple clang and LLVM 18 libraries, with Unix Makefiles because
Ninja is unavailable. No third-party source patch is used.

## Final five-strategy Node comparison

Each final strategy runs ten fresh alternating VJ/Node pairs, c16, 10,000 valid
responses per process on the same 19-path ordinary-source workload. Fifty pairs
validate one million responses. These are final acceptance scores for each
binary, not causal before/after estimates for unchanged strategies.

VJ absolute medians:

| Build flag | Ready ms | All paths ms | Responses/s | p95 ms | CPU ms/response | End RSS MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 95.816 | 101.540 | 10186.719 | 3.075 | 0.150 | 123.914 |
| cpp-typed-slot-interpreter | 81.144 | 85.941 | 9924.199 | 3.215 | 0.130 | 84.336 |
| cpp-tiered-jit | 94.496 | 100.087 | 9691.380 | 3.236 | 0.235 | 144.953 |
| cpp-trace-jit | 96.103 | 105.899 | 5793.823 | 5.413 | 0.205 | 101.414 |
| cpp-whole-program-aot | 94.617 | 101.584 | 9064.864 | 3.415 | 0.250 | 141.164 |

Paired VJ/Node median ratios:

| Build flag | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 1.531 | 1.462 | 0.665 | 1.728 | 2.027 | 1.400 |
| cpp-typed-slot-interpreter | 1.330 | 1.258 | 0.647 | 1.802 | 1.750 | 0.907 |
| cpp-tiered-jit | 1.527 | 1.469 | 0.629 | 1.825 | 3.197 | 1.554 |
| cpp-trace-jit | 1.587 | 1.568 | 0.379 | 3.036 | 2.764 | 1.093 |
| cpp-whole-program-aot | 1.557 | 1.499 | 0.589 | 1.912 | 3.378 | 1.531 |

Typed passes all six sampled gates. Native CPU/response remains approximately
2.027 times Node and still fails the two-times gate; it is not rounded into a
pass. Tiered and AOT still fail CPU/response. Trace still fails throughput, p95,
and CPU/response. Full authenticated/mutation/media/HTML parity, graceful
shutdown, warm artifact startup, and longer-load Node gates remain unaccepted.
The full goal is active; no Rust fallback is selected because C++ changes have
measured effects.

[Stage manifest with both runtimes' absolute values, ranges, intervals, source
and binary identities, flags, and raw evidence](../plan/evidence/cpp-native-codegen-tier-five-stage-2026-10-01.json).
Retained products and raw logs are under
`zig-out/performance/cpp-native-codegen-tier-2026-10-01/`.
