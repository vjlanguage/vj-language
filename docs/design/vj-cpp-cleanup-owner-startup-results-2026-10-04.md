# C++ Cleanup-Owner Cold-Source Startup Results

## Evidence boundary

All five rebuilt ReleaseFast C++ products passed 180 ordinary-source gates.
The fixed VJBlog source workload then ran ten alternating VJ/Node pairs per
strategy at concurrency 16 with 1,000 validated load requests per process.
All 100,000 load responses and all 100 normal process exits were retained.
The ordinary source path has caching and diagnostic tracing disabled; full
static checking remains required before user effects. Both implementations use
the fixed SQLite 3.53.4 dependency and DELETE + FULL storage contract.

Terminal startup acquisition and independent strict replay both exited zero.
Replay verifies workload/response/lifecycle/resource evidence, source/product
identity, all ten retained pairs, absolute medians/ranges and paired ratios.
Bootstrap confidence intervals are not independently replayed.

These are cold-source startup and short-load resource results. The short load
does not qualify sustained throughput, write latency or steady-state CPU.
Long public-read and persisted category-edit acquisition and strict replay are
complete; see [the full matrix](vj-cpp-cleanup-owner-five-policy-results-2026-10-04.md).
The full matrix retains one trace-JIT write p95 failure.
Valid-artifact warm startup and broader workload/platform acceptance are unknown.

## Absolute values and paired ratios

Every cell below is median [minimum, maximum] across ten observations.
Ratios are medians and ranges of the ten individual VJ/Node pairs, so they
need not equal the ratio of absolute medians. Lower is better for these metrics.

### First valid health response

Absolute values use ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.888 [38.143, 45.141] | 60.669 [59.617, 72.176] | 0.684 [0.625, 0.741] |
| cpp-typed-slot-interpreter | 40.851 [37.528, 44.208] | 60.951 [57.866, 71.243] | 0.653 [0.615, 0.749] |
| cpp-tiered-jit | 43.712 [38.810, 46.989] | 60.600 [59.343, 61.674] | 0.719 [0.635, 0.764] |
| cpp-trace-jit | 39.116 [38.218, 44.422] | 60.892 [57.273, 65.193] | 0.670 [0.586, 0.740] |
| cpp-whole-program-aot | 49.423 [44.850, 50.709] | 60.546 [59.901, 62.947] | 0.809 [0.713, 0.838] |

### All representative paths ready

Absolute values use ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 50.241 [44.463, 55.929] | 69.369 [68.353, 82.003] | 0.701 [0.640, 0.743] |
| cpp-typed-slot-interpreter | 47.062 [44.305, 53.129] | 69.599 [66.943, 80.731] | 0.664 [0.621, 0.767] |
| cpp-tiered-jit | 50.430 [45.553, 54.545] | 69.639 [68.056, 77.104] | 0.726 [0.654, 0.762] |
| cpp-trace-jit | 45.875 [44.910, 54.514] | 69.778 [66.089, 75.080] | 0.681 [0.598, 0.775] |
| cpp-whole-program-aot | 55.568 [50.808, 59.538] | 69.446 [68.644, 76.594] | 0.768 [0.698, 0.845] |

### CPU through first valid health response

Absolute values use ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 37.795 [37.418, 39.793] | 65.021 [63.437, 69.963] | 0.582 [0.569, 0.598] |
| cpp-typed-slot-interpreter | 36.982 [36.382, 37.421] | 65.045 [63.799, 73.460] | 0.571 [0.509, 0.578] |
| cpp-tiered-jit | 41.831 [37.456, 45.226] | 65.298 [64.103, 66.624] | 0.636 [0.562, 0.706] |
| cpp-trace-jit | 37.271 [36.848, 37.763] | 65.400 [64.123, 69.154] | 0.569 [0.533, 0.583] |
| cpp-whole-program-aot | 43.925 [43.496, 45.949] | 64.863 [63.847, 68.986] | 0.677 [0.631, 0.713] |

### CPU through all paths ready

Absolute values use ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 41.434 [41.041, 43.738] | 73.344 [71.867, 78.050] | 0.567 [0.553, 0.583] |
| cpp-typed-slot-interpreter | 39.772 [39.089, 40.182] | 73.228 [71.864, 82.191] | 0.543 [0.489, 0.551] |
| cpp-tiered-jit | 51.275 [40.297, 55.325] | 73.831 [72.620, 74.189] | 0.695 [0.543, 0.748] |
| cpp-trace-jit | 40.330 [39.718, 40.585] | 74.089 [72.280, 78.979] | 0.547 [0.506, 0.557] |
| cpp-whole-program-aot | 46.578 [46.038, 48.530] | 73.402 [72.095, 78.286] | 0.634 [0.588, 0.668] |

### Peak RSS through short load and shutdown

Absolute values use MiB.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.758 [43.469, 44.031] | 89.289 [84.688, 89.719] | 0.491 [0.486, 0.518] |
| cpp-typed-slot-interpreter | 43.070 [42.859, 43.234] | 89.391 [84.734, 89.625] | 0.482 [0.479, 0.510] |
| cpp-tiered-jit | 63.453 [62.125, 63.984] | 89.555 [89.328, 89.906] | 0.710 [0.691, 0.714] |
| cpp-trace-jit | 43.109 [43.031, 43.484] | 89.344 [84.469, 89.750] | 0.483 [0.479, 0.512] |
| cpp-whole-program-aot | 50.023 [49.891, 50.234] | 89.398 [84.172, 89.750] | 0.559 [0.556, 0.597] |

## Interpretation

All first-health and all-path startup pairs remain below the 2x initial
time gate for this fixed application. Startup CPU and measured short-load peak
RSS pairs also remain below 2x. This does not establish the complete performance
goal, and does not attribute differences from older cohorts solely to this
cleanup integration. No pair or outlier was discarded.

The implementation keeps checkpoint/native-close work on the cleanup worker and
retains separate outcomes. Ordinary product WAL remains disabled. Checkpoint
I/O-error, recovery and remaining storage-profile gates are still required
before rollout. The earlier AOT write p95 outlier is not resolved by startup data.

## Reproduction and retained evidence

Build commands select `-Dcpp-solution=<strategy> -Doptimize=ReleaseFast`.
Build/source evidence is in
`docs/plan/evidence/cpp-cleanup-owner-five-products-2026-10-04/`.
Raw startup reports, exact environment/commands, source/product/dependency pins
and independent replay are in
`docs/plan/evidence/cpp-cleanup-owner-delete-performance-2026-10-04/`.

The completed invocations are `startup-acquisition` using
`acquire_startup_final.py`, and `independent-strict-startup-replay` using
`replay_startup_strict.py`, both through the retained `run_stage_controlled.py`.
Do not rerun into the existing acquisition journals; use a fresh evidence stage.
Historical copied rendering helpers are hash prerequisites only and must not be
executed to overwrite earlier publication documents. Publish this generation
under new document names.

Rust/Cargo preservation remains 3,399 unchanged files against the fixed baseline.
