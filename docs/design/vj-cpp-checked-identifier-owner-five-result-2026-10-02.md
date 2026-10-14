# Checked Identifier Owner: Five C++ Strategy Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: five compiled strategies validated on sampled public reads; overall goal incomplete.

## Scope and method

The change consumes the checked defining module for imported function signature hydration and avoids unused path-based queries for already concrete signatures. Rust and Cargo were not modified. All strategies use their existing `-Dcpp-solution` build flags and ordinary `vj run vjblog/api.vj`.

Each strategy ran ten alternating VJ/Node pairs at concurrency 16, with 10,000 responses per process over the same 19 public read routes and populated-response-contract-v2 dataset. Status, bodies, and relevant headers were checked for every counted response. Total comparison responses: 1,000,000, plus the separately recorded 200,000 before/after responses. Source cache and prepared execution were disabled; database provisioning preceded measured application readiness. Builds and benchmarks ran sequentially.

## Paired VJ/Node medians

| Strategy / build flag | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.3843 | 1.3234 | 0.6677 | 1.7152 | 2.0133 | 1.1576 |
| cpp-typed-slot-interpreter | 1.1467 | 1.1060 | 0.6937 | 1.6803 | 1.6622 | 0.7213 |
| cpp-tiered-jit | 1.3360 | 1.2782 | 0.6525 | 1.7590 | 3.1361 | 1.2870 |
| cpp-trace-jit | 1.3946 | 1.3871 | 0.3834 | 2.9954 | 2.7279 | 0.9078 |
| cpp-whole-program-aot | 1.3590 | 1.3183 | 0.5937 | 1.9093 | 3.3446 | 1.3410 |

Typed-slot passes the six sampled metric gates. Native CPU is near the 2x threshold and must be read with its confidence interval. Tiered and AOT CPU fail; trace throughput, p95, and CPU fail. These are per-metric outcomes; advantages do not cancel failing metrics.

## Absolute values, variation, and confidence

Values below are medians with observed min–max ranges. Ratio intervals are 95% bootstrap intervals for paired medians; all raw observations remain in the linked JSON. RSS is bytes at the end of load, not peak RSS.

### native

| Metric | VJ median [min, max] | Node median [min, max] | VJ/Node 95% interval | Gate |
|---|---:|---:|---:|---|
| timeToReadyMs | 83.4834 [80.0401, 89.6682] | 61.9521 [58.0956, 116.283] | 1.262850–1.397254 | Pass |
| timeToAllPathsReadyMs | 89.1073 [85.7884, 95.2006] | 69.0294 [64.943, 123.698] | 1.219546–1.333420 | Pass |
| throughputRequestsPerSecond | 10221.2 [10058.3, 10275.6] | 15299.6 [14923.9, 15446] | 0.664255–0.671534 | Pass |
| latencyP95Ms | 3.06529 [3.05383, 3.10279] | 1.79031 [1.77417, 1.83238] | 1.706957–1.723768 | Pass |
| cpuMsPerValidatedResponse | 0.15 [0.149, 0.152] | 0.075 [0.074, 0.077] | 1.993333–2.027027 | Unstable |
| rssBytesAtEnd | 1.12452e+08 [1.12034e+08, 1.12706e+08] | 9.71244e+07 [9.26351e+07, 9.80419e+07] | 1.151121–1.208385 | Pass |

[Raw observations](../plan/evidence/cpp-checked-identifier-owner-five-native.json).

### typed-slot-interpreter

| Metric | VJ median [min, max] | Node median [min, max] | VJ/Node 95% interval | Gate |
|---|---:|---:|---:|---|
| timeToReadyMs | 70.1363 [69.5212, 75.1708] | 62.4988 [58.3035, 67.608] | 1.059755–1.212885 | Pass |
| timeToAllPathsReadyMs | 74.9532 [74.1555, 82.6617] | 69.4522 [65.3816, 74.6792] | 1.023164–1.155609 | Pass |
| throughputRequestsPerSecond | 10648.5 [10513, 10678.9] | 15344 [15261.3, 15467.3] | 0.688551–0.695927 | Pass |
| latencyP95Ms | 2.99396 [2.98133, 3.02663] | 1.7795 [1.75404, 1.80529] | 1.676806–1.690940 | Pass |
| cpuMsPerValidatedResponse | 0.123 [0.122, 0.124] | 0.074 [0.073, 0.075] | 1.644324–1.671233 | Pass |
| rssBytesAtEnd | 7.04266e+07 [7.01891e+07, 7.06642e+07] | 9.73619e+07 [9.29628e+07, 9.79763e+07] | 0.720067–0.739735 | Pass |

[Raw observations](../plan/evidence/cpp-checked-identifier-owner-five-typed-slot-interpreter.json).

### tiered

| Metric | VJ median [min, max] | Node median [min, max] | VJ/Node 95% interval | Gate |
|---|---:|---:|---:|---|
| timeToReadyMs | 83.2456 [80.4873, 87.8815] | 61.5821 [58.6916, 66.764] | 1.285144–1.395993 | Pass |
| timeToAllPathsReadyMs | 88.755 [86.2532, 97.2721] | 68.8887 [65.7387, 73.7614] | 1.236723–1.337945 | Pass |
| throughputRequestsPerSecond | 9960.38 [9579.72, 10136.3] | 15335.9 [15136.6, 15508.1] | 0.638121–0.656249 | Pass |
| latencyP95Ms | 3.14608 [3.07783, 3.34563] | 1.78283 [1.76708, 1.81679] | 1.739004–1.823552 | Pass |
| cpuMsPerValidatedResponse | 0.2305 [0.227, 0.238] | 0.074 [0.073, 0.075] | 3.081081–3.167748 | Fail |
| rssBytesAtEnd | 1.24805e+08 [1.18817e+08, 1.25649e+08] | 9.71571e+07 [9.26188e+07, 9.7665e+07] | 1.273478–1.347595 | Pass |

[Raw observations](../plan/evidence/cpp-checked-identifier-owner-five-tiered.json).

### trace

| Metric | VJ median [min, max] | Node median [min, max] | VJ/Node 95% interval | Gate |
|---|---:|---:|---:|---|
| timeToReadyMs | 83.8438 [81.7049, 91.0432] | 60.3803 [58.9706, 66.7005] | 1.363896–1.440258 | Pass |
| timeToAllPathsReadyMs | 93.5633 [91.3408, 103.31] | 67.4933 [66.1372, 73.6677] | 1.363571–1.432984 | Pass |
| throughputRequestsPerSecond | 5878.16 [5804.37, 5992.93] | 15374.3 [15110.7, 15422.8] | 0.382506–0.386259 | Fail |
| latencyP95Ms | 5.33525 [5.23688, 5.39842] | 1.78112 [1.77046, 1.79942] | 2.980267–3.001103 | Fail |
| cpuMsPerValidatedResponse | 0.202 [0.199, 0.205] | 0.0745 [0.073, 0.075] | 2.700000–2.731532 | Fail |
| rssBytesAtEnd | 8.8449e+07 [8.83098e+07, 8.86211e+07] | 9.74111e+07 [9.30775e+07, 9.80746e+07] | 0.903756–0.948312 | Pass |

[Raw observations](../plan/evidence/cpp-checked-identifier-owner-five-trace.json).

### whole-program-aot

| Metric | VJ median [min, max] | Node median [min, max] | VJ/Node 95% interval | Gate |
|---|---:|---:|---:|---|
| timeToReadyMs | 82.5948 [81.1433, 89.8787] | 60.9176 [59.1217, 66.185] | 1.279801–1.389730 | Pass |
| timeToAllPathsReadyMs | 89.0409 [87.9165, 96.5133] | 68.4854 [66.1567, 72.925] | 1.242960–1.336583 | Pass |
| throughputRequestsPerSecond | 9143.72 [9068.26, 9178.16] | 15400.1 [15211.6, 15495.9] | 0.592094–0.595819 | Pass |
| latencyP95Ms | 3.39271 [3.35892, 3.42917] | 1.77956 [1.75042, 1.80796] | 1.889560–1.922770 | Pass |
| cpuMsPerValidatedResponse | 0.2475 [0.246, 0.25] | 0.074 [0.073, 0.075] | 3.315586–3.378378 | Fail |
| rssBytesAtEnd | 1.30433e+08 [1.29155e+08, 1.31236e+08] | 9.73537e+07 [9.27334e+07, 9.77633e+07] | 1.333054–1.377906 | Pass |

[Raw observations](../plan/evidence/cpp-checked-identifier-owner-five-whole-program-aot.json).

## Correctness and controlled interpretation

Debug and ReleaseFast product acceptance passed IR, lambda semantic, lambda type, module, and semantic-analyzer suites. All 55 ordinary fixtures and 10 builtin ownership fixtures across five flags passed. Scoped review found no lifetime or correctness blocker. The broader W15 suite is not proven green.

The ten-pair controlled comparison against the contiguous-activation stage shows no statistically established readiness gain. Throughput decreases about 0.26% and p95 increases about 0.33%; CPU and end RSS intervals include 1. This owner change is not a performance breakthrough. [Controlled results](vj-cpp-checked-identifier-owner-decision-2026-10-02.md).

Full authenticated/mutation/media/HTML equivalence, warm source-free artifact startup, peak RSS, long-run behavior, and graceful shutdown parity remain incomplete. The generic IR-to-checked-CFG chain remains implemented. The current result does not establish the mainstream-language goal.

## Reproduction and identity

Retained immutable binaries and helper scripts: `zig-out/performance/cpp-checked-identifier-owner-2026-10-02`. Run `run_acceptance.py`, `run_builtin_fixtures.py`, and `run_controlled_comparison.py` sequentially. The controlled baseline is the retained contiguous-activation typed-slot binary.

[Stage manifest](../plan/evidence/cpp-checked-identifier-owner-stage.json) records build flags, compiler/launcher/source/helper hashes, environment, source revision, and dirty-worktree status. Logs and helper copies are preserved under `docs/plan/evidence/cpp-checked-identifier-owner-*`.
