# C++ Component Provider: Current Public-Read Results

Status: native macOS ARM64 ReleaseFast, ordinary cold-source public-read application comparison. The broader language goal remains incomplete.

## Generation and workload

This is the same authenticated component-linked product generation as the [persisted-edit comparison](vj-cpp-component-provider-category-edit-results-2026-10-03.md): 7,397 inputs, 124 product files and 155 passed ordinary-source contracts. No production inputs changed between the two acquisitions. Node is v24.14.1 with Express 5.2.1.

Each of five policies ran ten alternating VJ/Node pairs at concurrency 16, with 120,000 requests per process across an explicit ordered list of 19 populated read routes. Routes include health, metadata, pagination, post/page retrieval, archive, feed, search, categories, tags and expected 404 cases. Bodies, headers, expected statuses and normal shutdown were validated. Every path receives a validated warmup request; warmup is excluded from sustained throughput and CPU. Source cache and runtime/client diagnostics were disabled. Cold source does not imply purged OS filesystem caches.

All 12,000,000 responses and 100 normal exits were retained. Independent verification reproduced all 90 bootstrap intervals and all 300 individual metric gates passed. No pairs were excluded. Combined with persisted edits, the current generation has 13,000,000 validated responses, 200 normal exits, 180 reproduced intervals and 600/600 individual gate passes.

## Absolute measurements and paired ratios

Entries show median [observed min–max]. Paired ratios are medians of VJ/Node pair ratios; they need not equal the ratio of separate medians. Confidence intervals use 10,000 percentile bootstrap replicates, seed 20260927. Throughput must be at least 0.5x Node; each other measured metric must be at most 2x. RSS is the end-of-load sample, not peak memory.

| Policy | Metric | VJ median [range] | Node median [range] | Paired ratio [95% CI] | Status |
|---|---|---:|---:|---:|---|
| cpp-native-baseline | First valid response (ms) | 43.530 [39.259–44.878] | 60.764 [59.598–62.117] | 0.714 [0.640–0.741] | Pass |
| cpp-native-baseline | All 19 paths ready (ms) | 49.488 [44.556–50.993] | 68.808 [67.265–70.789] | 0.723 [0.643–0.735] | Pass |
| cpp-native-baseline | Valid responses/s | 20577.327 [20049.652–20743.759] | 16632.269 [16382.972–16689.832] | 1.239 [1.218–1.246] | Pass |
| cpp-native-baseline | p95 (ms) | 1.543 [1.531–1.552] | 1.694 [1.683–1.714] | 0.911 [0.906–0.913] | Pass |
| cpp-native-baseline | CPU/valid response (ms) | 0.065 [0.065–0.066] | 0.062 [0.062–0.063] | 1.052 [1.049–1.059] | Pass |
| cpp-native-baseline | End RSS (MiB) | 68.703 [67.531–69.328] | 109.258 [108.750–110.297] | 0.628 [0.621–0.632] | Pass |
| cpp-typed-slot-interpreter | First valid response (ms) | 44.684 [39.125–48.385] | 61.044 [60.009–62.111] | 0.727 [0.710–0.745] | Pass |
| cpp-typed-slot-interpreter | All 19 paths ready (ms) | 49.186 [43.771–55.457] | 69.047 [68.064–70.243] | 0.710 [0.692–0.721] | Pass |
| cpp-typed-slot-interpreter | Valid responses/s | 19097.118 [18775.634–19183.458] | 16608.287 [16545.274–16712.539] | 1.149 [1.142–1.154] | Pass |
| cpp-typed-slot-interpreter | p95 (ms) | 1.681 [1.673–1.694] | 1.697 [1.685–1.701] | 0.990 [0.987–0.996] | Pass |
| cpp-typed-slot-interpreter | CPU/valid response (ms) | 0.068 [0.068–0.069] | 0.062 [0.062–0.062] | 1.098 [1.095–1.105] | Pass |
| cpp-typed-slot-interpreter | End RSS (MiB) | 43.016 [42.906–43.516] | 109.195 [108.766–109.797] | 0.394 [0.393–0.397] | Pass |
| cpp-tiered-jit | First valid response (ms) | 45.218 [39.534–46.037] | 61.058 [60.151–66.226] | 0.740 [0.695–0.754] | Pass |
| cpp-tiered-jit | All 19 paths ready (ms) | 51.043 [44.900–52.134] | 69.108 [68.430–74.192] | 0.732 [0.698–0.743] | Pass |
| cpp-tiered-jit | Valid responses/s | 20732.263 [20440.172–20901.315] | 16642.291 [16588.574–16683.173] | 1.246 [1.244–1.252] | Pass |
| cpp-tiered-jit | p95 (ms) | 1.530 [1.521–1.536] | 1.697 [1.691–1.703] | 0.901 [0.898–0.905] | Pass |
| cpp-tiered-jit | CPU/valid response (ms) | 0.067 [0.066–0.067] | 0.062 [0.062–0.062] | 1.081 [1.077–1.083] | Pass |
| cpp-tiered-jit | End RSS (MiB) | 80.438 [78.859–81.266] | 109.391 [108.906–120.172] | 0.733 [0.727–0.739] | Pass |
| cpp-trace-jit | First valid response (ms) | 45.095 [43.327–48.555] | 61.980 [59.078–66.458] | 0.730 [0.707–0.751] | Pass |
| cpp-trace-jit | All 19 paths ready (ms) | 50.112 [48.053–55.804] | 69.856 [66.850–74.342] | 0.715 [0.694–0.740] | Pass |
| cpp-trace-jit | Valid responses/s | 18671.264 [18383.063–18738.070] | 16675.435 [16592.200–16740.586] | 1.119 [1.112–1.124] | Pass |
| cpp-trace-jit | p95 (ms) | 1.715 [1.710–1.730] | 1.690 [1.681–1.701] | 1.016 [1.010–1.020] | Pass |
| cpp-trace-jit | CPU/valid response (ms) | 0.069 [0.069–0.070] | 0.062 [0.062–0.062] | 1.122 [1.120–1.130] | Pass |
| cpp-trace-jit | End RSS (MiB) | 43.703 [43.250–43.828] | 109.602 [109.094–120.406] | 0.398 [0.380–0.400] | Pass |
| cpp-whole-program-aot | First valid response (ms) | 89.543 [86.576–100.728] | 61.061 [59.295–64.114] | 1.474 [1.450–1.497] | Pass |
| cpp-whole-program-aot | All 19 paths ready (ms) | 94.440 [91.527–108.051] | 69.214 [67.712–71.450] | 1.367 [1.351–1.391] | Pass |
| cpp-whole-program-aot | Valid responses/s | 19078.233 [18835.467–19163.156] | 16687.770 [16577.777–16791.293] | 1.143 [1.137–1.148] | Pass |
| cpp-whole-program-aot | p95 (ms) | 1.684 [1.676–1.694] | 1.690 [1.680–1.699] | 0.996 [0.992–1.000] | Pass |
| cpp-whole-program-aot | CPU/valid response (ms) | 0.068 [0.068–0.069] | 0.062 [0.061–0.062] | 1.101 [1.096–1.105] | Pass |
| cpp-whole-program-aot | End RSS (MiB) | 81.648 [81.562–82.047] | 109.297 [108.734–109.875] | 0.746 [0.745–0.751] | Pass |

## Interpretation and limits

The four non-AOT first-valid-response medians are 43.5–45.2 ms versus Node at 60.8–62.0 ms. Complete AOT is 89.5 ms against 61.1 ms; its paired ratio is 1.474x. Read throughput ratios range from 1.119x to 1.246x. CPU per valid response remains 1.052–1.122x Node. These costs are reported separately.

This cohort passes the initial measured gates for the sampled read workload. It does not prove complete application differential equivalence, valid-artifact warm startup, startup CPU, peak memory, long-duration behavior, broader workloads or platform/profile parity. Non-macOS and sanitizer ordinary builds currently reject configuration pending ABI qualification. The five policies remain separate experiments, not a runtime selector.

The old constant-address generation reported three failing individual persisted-edit p95 gates; those historical failures remain retained. The new cohorts were not a controlled interleaved old/new experiment. A current pass does not explain the old tail events or establish an exact causal saving from linking changes.

## Rejected configuration and reproducibility

The first public-read attempt omitted the explicit path environment variable and would have used the three-route harness default. It was terminated during the first policy; its driver, command journal, logs and exit record are retained as rejected evidence. No result from it is scored. The accepted acquisition uses fresh `public-read-19paths` paths and an exact ordered route setting, independently checked against the report contract.

[Evidence archive](../plan/evidence/cpp-component-provider-five-policy-2026-10-03/README.md) (unavailable), [raw-statistic verification](../plan/evidence/cpp-component-provider-five-policy-2026-10-03/public-read-verification.json) (unavailable), and `public-read-19paths-comparison-commands.json` retain identities, exact commands/environment, raw rows and all gate outcomes. Reproduction requires unchanged authenticated inputs and fresh output paths; drivers deliberately refuse overwrite.
