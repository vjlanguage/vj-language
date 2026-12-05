# C++ Component Provider: Current Persisted-Edit Results

Status: measured on native macOS ARM64 ReleaseFast; category-edit only. The mainstream-language goal is not complete.

## Changes and evidence

The ordinary C++ command lowers fully checked source directly to checked CFG. The old generic-IR stage is absent. This candidate replaces monolithic LLVM linkage with an explicitly component-linked provider and a native export allowlist. The build uses one shared CMake recipe; no Rust or Cargo source was modified. Four providers expose exactly their two query functions and have no monolithic LLVM dependency. These properties alone do not establish a speedup.

The retained generation authenticates 7,397 product inputs and 124 product files. All 155 ordinary-source contracts passed before acquisition. Each policy ran ten alternating VJ/Node pairs at concurrency 16 with 10,000 authenticated category edits per process. Response bodies, headers, persistence and graceful exit were checked. Source caching and runtime/client diagnostic instrumentation were disabled. Cold source execution does not mean purged OS file caches. Node is v24.14.1 with Express 5.2.1.

The independent verifier reproduced 90 bootstrap intervals from raw rows and checked all 300 individual gates: all passed. Across five policies, 1,000,000 validated responses and 100 normal exits were retained. No pairs were excluded.

## Measurements

Each row shows VJ and Node medians with observed min–max ranges. Ratios are medians of paired VJ/Node values, not ratios of separately computed medians. Intervals are 95% percentile bootstrap intervals (10,000 replicates, seed 20260927). Throughput must be at least 0.5x; other metrics must be at most 2x. RSS is the end-of-load sample, not peak memory.

| Policy | Metric | VJ median [range] | Node median [range] | Paired ratio [95% CI] | Status |
|---|---|---:|---:|---:|---|
| cpp-native-baseline | First valid response (ms) | 43.317 [39.032–45.132] | 60.364 [59.021–67.521] | 0.670 [0.654–0.700] | Pass |
| cpp-native-baseline | All registered probe paths ready (ms) | 97.873 [92.401–100.574] | 131.561 [129.080–143.131] | 0.720 [0.714–0.733] | Pass |
| cpp-native-baseline | Valid responses/s | 3942.800 [3823.878–3981.172] | 3288.231 [2961.956–3338.581] | 1.194 [1.175–1.275] | Pass |
| cpp-native-baseline | p95 (ms) | 4.646 [4.613–4.935] | 8.422 [8.296–9.217] | 0.554 [0.531–0.562] | Pass |
| cpp-native-baseline | CPU/valid response (ms) | 0.322 [0.318–0.326] | 0.284 [0.280–0.306] | 1.131 [1.077–1.149] | Pass |
| cpp-native-baseline | End RSS (MiB) | 72.117 [71.703–74.000] | 95.016 [94.703–95.406] | 0.760 [0.755–0.763] | Pass |
| cpp-typed-slot-interpreter | First valid response (ms) | 44.217 [39.489–45.244] | 60.491 [58.763–61.600] | 0.725 [0.687–0.748] | Pass |
| cpp-typed-slot-interpreter | All registered probe paths ready (ms) | 97.296 [92.298–103.309] | 132.438 [129.440–132.966] | 0.735 [0.728–0.750] | Pass |
| cpp-typed-slot-interpreter | Valid responses/s | 3860.395 [3723.386–3909.844] | 3260.967 [3168.662–3339.740] | 1.183 [1.166–1.201] | Pass |
| cpp-typed-slot-interpreter | p95 (ms) | 4.698 [4.606–4.832] | 8.479 [8.388–8.641] | 0.555 [0.545–0.558] | Pass |
| cpp-typed-slot-interpreter | CPU/valid response (ms) | 0.328 [0.324–0.335] | 0.283 [0.278–0.287] | 1.161 [1.150–1.175] | Pass |
| cpp-typed-slot-interpreter | End RSS (MiB) | 42.852 [42.750–43.078] | 94.883 [94.625–95.188] | 0.452 [0.451–0.453] | Pass |
| cpp-tiered-jit | First valid response (ms) | 44.384 [39.167–45.441] | 60.757 [59.411–67.201] | 0.717 [0.676–0.735] | Pass |
| cpp-tiered-jit | All registered probe paths ready (ms) | 98.533 [93.044–102.841] | 133.807 [132.107–140.730] | 0.735 [0.710–0.743] | Pass |
| cpp-tiered-jit | Valid responses/s | 3939.200 [3563.855–4000.983] | 3246.547 [3158.424–3297.415] | 1.205 [1.163–1.223] | Pass |
| cpp-tiered-jit | p95 (ms) | 4.656 [4.488–6.361] | 8.600 [8.399–8.684] | 0.542 [0.536–0.585] | Pass |
| cpp-tiered-jit | CPU/valid response (ms) | 0.347 [0.344–0.372] | 0.285 [0.284–0.295] | 1.215 [1.200–1.250] | Pass |
| cpp-tiered-jit | End RSS (MiB) | 92.305 [90.531–93.188] | 94.828 [94.375–95.109] | 0.972 [0.968–0.978] | Pass |
| cpp-trace-jit | First valid response (ms) | 44.439 [39.781–52.055] | 60.311 [57.920–67.130] | 0.737 [0.664–0.766] | Pass |
| cpp-trace-jit | All registered probe paths ready (ms) | 98.961 [93.225–113.089] | 133.787 [131.630–139.644] | 0.736 [0.716–0.750] | Pass |
| cpp-trace-jit | Valid responses/s | 3827.051 [3630.095–3888.557] | 3250.679 [3074.862–3290.760] | 1.178 [1.153–1.192] | Pass |
| cpp-trace-jit | p95 (ms) | 4.850 [4.680–5.077] | 8.652 [8.441–8.955] | 0.562 [0.549–0.570] | Pass |
| cpp-trace-jit | CPU/valid response (ms) | 0.335 [0.329–0.340] | 0.286 [0.283–0.302] | 1.168 [1.155–1.175] | Pass |
| cpp-trace-jit | End RSS (MiB) | 43.227 [43.141–43.500] | 94.938 [94.438–95.203] | 0.456 [0.455–0.456] | Pass |
| cpp-whole-program-aot | First valid response (ms) | 87.601 [87.018–91.714] | 61.617 [60.391–72.344] | 1.426 [1.314–1.465] | Pass |
| cpp-whole-program-aot | All registered probe paths ready (ms) | 142.350 [140.844–149.031] | 135.975 [134.943–146.220] | 1.047 [1.010–1.073] | Pass |
| cpp-whole-program-aot | Valid responses/s | 3785.682 [3559.599–3856.868] | 3210.961 [3081.508–3259.750] | 1.177 [1.138–1.197] | Pass |
| cpp-whole-program-aot | p95 (ms) | 4.816 [4.699–5.230] | 8.665 [8.495–8.922] | 0.556 [0.547–0.570] | Pass |
| cpp-whole-program-aot | CPU/valid response (ms) | 0.332 [0.328–0.346] | 0.290 [0.285–0.296] | 1.148 [1.137–1.161] | Pass |
| cpp-whole-program-aot | End RSS (MiB) | 81.508 [81.141–81.953] | 94.883 [94.469–95.438] | 0.858 [0.856–0.863] | Pass |

## Interpretation and remaining work

Four non-AOT policies have first-valid-response medians of 43.3–44.4 ms; whole-program AOT is 87.6 ms. Its paired startup ratio is 1.426x Node. Persisted-edit throughput ratios are 1.177–1.205x Node. CPU per valid response remains higher at 1.131–1.215x Node despite the higher throughput; those are separate metrics.

The previous archived AOT startup median was approximately 96.6 ms. The generations were not interleaved as a controlled old/new experiment. This new cohort establishes current Node-relative behavior, but does not establish that component linkage caused that difference. Owner-specific attribution remains required.

The workload validates this sampled route, not complete application differential equivalence. [Public-read remeasurement](vj-cpp-component-provider-public-read-results-2026-10-03.md) for this generation is independently verified; all 300 read gates also pass. Valid-artifact warm startup, startup CPU, peak RSS, long-duration tail behavior, broader applications and platform/profile parity remain open. Ordinary non-macOS and sanitizer builds currently reject configuration pending ABI qualification; this candidate must not be presented as a complete platform replacement.

## Reproduction and retained evidence

Use the frozen drivers in [the evidence archive](../plan/evidence/cpp-component-provider-five-policy-2026-10-03/README.md) (unavailable) with unchanged authenticated inputs and a fresh output directory. Existing paths deliberately refuse overwrite. [Independent verification](../plan/evidence/cpp-component-provider-five-policy-2026-10-03/category-edit-verification.json) (unavailable) retains all ratios, statistics and gate results. `comparison-commands.json` and each policy report retain exact commands, environment, raw rows and provenance. The recorded launched acquisition driver precedes a subsequent guard correction accepting legitimate `Unstable` interval classifications; all actual cohorts completed successfully under the original driver.
