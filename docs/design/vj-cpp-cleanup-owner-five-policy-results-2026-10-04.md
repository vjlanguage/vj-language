# C++ Cleanup-Owner Five-Strategy Application Results

Status: qualified fixed application matrix; the overall goal remains active.

## Qualified generation and equivalent workload

Five fresh ReleaseFast C++ products were selected by `-Dcpp-solution=<policy>`.
All builds completed, build-info confirmed each strategy, and 180 ordinary
`vj run` source gates passed. The pinned generation contains 85,503 source
files; 3,399 Rust/Cargo files remain unchanged against the fixed baseline.

The matrix contains fifteen cohorts: five cold-source startup cohorts with
1,000 requests per process, five public-read cohorts with 120,000 per process,
and five authenticated category-edit cohorts with 10,000 per process. Each
cohort retains ten alternating VJ/Node pairs at concurrency 16. All 13,100,000
validated load responses and 300 normal exits are retained; no pair or outlier
was filtered. Reads cover nineteen representative paths including expected
404 responses. Writes validate exact per-client database state before and
after graceful shutdown and through a public HTTP read.

Both implementations use SQLite 3.53.4 and DELETE + FULL. Ordinary source
execution has caching and diagnostic tracing disabled. WAL is not enabled.
Startup and extended acquisition, then independent strict replay, all exited
zero. Raw response, lifecycle, resource conversion, source/product/dependency
identity, pairing and absolute/paired summary values were independently checked.
Bootstrap confidence intervals were not independently replayed.

## Summary

Cold first-health paired medians remain 0.653–0.809 of Node. Sustained read
throughput paired medians are 1.121–1.197 of Node; write throughput medians
are 1.245–1.301. Read CPU per response medians are 1.158–1.186 of Node, and
write CPU medians are 1.077–1.138. Lower startup time and higher throughput do
not cancel a tail-latency failure or the measured additional CPU per response.

Exactly one of 600 individual long-load core checks fails: trace JIT category
edit, round 10, p95 26.443792 ms versus Node 9.129 ms, ratio 2.896680.
Consequently the initial stable performance gate is not satisfied by all
observed pairs. The corresponding throughput ratio is 0.694710 and passes
the throughput floor; all remaining core checks pass in these fixed scenes.

## Absolute values, variation and paired ratios

Each cell is median [minimum, maximum] across ten observations. Paired ratios
are calculated per round before aggregation. Throughput is better when higher;
time, CPU and memory are better when lower. The short startup cohort is reported
separately and its load does not qualify sustained throughput or CPU.

### public-read

120,000 load requests per process, concurrency 16.

#### First valid health response

Absolute unit: ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 44.752 [39.213, 70.641] | 61.638 [59.367, 68.581] | 0.710 [0.639, 1.037] |
| cpp-typed-slot-interpreter | 39.542 [39.091, 46.277] | 61.497 [59.020, 68.005] | 0.656 [0.577, 0.764] |
| cpp-tiered-jit | 41.781 [39.121, 45.644] | 61.774 [61.650, 74.184] | 0.636 [0.580, 0.739] |
| cpp-trace-jit | 45.663 [39.161, 71.134] | 67.984 [61.594, 96.486] | 0.740 [0.461, 1.061] |
| cpp-whole-program-aot | 51.859 [50.411, 52.028] | 61.550 [60.430, 68.168] | 0.844 [0.740, 0.861] |

#### All paths ready

Absolute unit: ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 51.952 [46.775, 78.542] | 71.287 [69.038, 78.822] | 0.718 [0.661, 1.008] |
| cpp-typed-slot-interpreter | 46.838 [46.078, 54.438] | 71.168 [68.437, 77.600] | 0.674 [0.599, 0.774] |
| cpp-tiered-jit | 49.636 [46.832, 54.064] | 71.587 [71.227, 84.054] | 0.657 [0.601, 0.744] |
| cpp-trace-jit | 53.206 [46.380, 78.470] | 77.989 [70.954, 106.826] | 0.735 [0.488, 1.012] |
| cpp-whole-program-aot | 58.613 [58.106, 60.861] | 71.126 [69.879, 77.995] | 0.823 [0.751, 0.841] |

#### Sustained throughput

Absolute unit: responses/s.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 18440.490 [18045.669, 21214.277] | 16406.543 [16312.320, 17777.569] | 1.126 [1.102, 1.195] |
| cpp-typed-slot-interpreter | 18559.451 [18270.473, 18675.815] | 16387.638 [16081.213, 16412.665] | 1.132 [1.114, 1.158] |
| cpp-tiered-jit | 19584.070 [19308.841, 19687.098] | 16379.104 [16237.141, 16436.991] | 1.197 [1.175, 1.209] |
| cpp-trace-jit | 18384.898 [17818.606, 20546.561] | 17137.797 [16316.602, 18077.998] | 1.121 [1.009, 1.138] |
| cpp-whole-program-aot | 18840.869 [18477.356, 18890.579] | 16387.104 [16299.939, 16469.780] | 1.150 [1.128, 1.159] |

#### End-to-end p95 latency

Absolute unit: ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 1.753 [1.523, 1.773] | 1.719 [1.565, 1.729] | 1.019 [0.969, 1.035] |
| cpp-typed-slot-interpreter | 1.740 [1.732, 1.761] | 1.723 [1.714, 1.755] | 1.009 [0.992, 1.023] |
| cpp-tiered-jit | 1.665 [1.657, 1.675] | 1.722 [1.712, 1.740] | 0.966 [0.957, 0.978] |
| cpp-trace-jit | 1.711 [1.570, 1.764] | 1.638 [1.546, 1.730] | 1.021 [1.012, 1.066] |
| cpp-whole-program-aot | 1.726 [1.720, 1.744] | 1.723 [1.714, 1.731] | 1.002 [0.993, 1.012] |

#### CPU per validated response

Absolute unit: ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.074 [0.064, 0.075] | 0.063 [0.058, 0.063] | 1.183 [1.105, 1.193] |
| cpp-typed-slot-interpreter | 0.074 [0.073, 0.075] | 0.063 [0.063, 0.064] | 1.174 [1.156, 1.194] |
| cpp-tiered-jit | 0.073 [0.073, 0.074] | 0.063 [0.063, 0.063] | 1.163 [1.152, 1.176] |
| cpp-trace-jit | 0.073 [0.066, 0.075] | 0.060 [0.057, 0.063] | 1.186 [1.153, 1.246] |
| cpp-whole-program-aot | 0.073 [0.073, 0.074] | 0.063 [0.063, 0.063] | 1.158 [1.149, 1.168] |

#### Peak RSS through load

Absolute unit: MiB.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 44.562 [44.125, 44.812] | 110.266 [109.875, 122.062] | 0.402 [0.367, 0.405] |
| cpp-typed-slot-interpreter | 43.820 [43.406, 43.891] | 110.266 [110.016, 110.469] | 0.397 [0.394, 0.399] |
| cpp-tiered-jit | 78.570 [77.750, 79.297] | 110.211 [109.500, 122.641] | 0.713 [0.638, 0.721] |
| cpp-trace-jit | 43.742 [43.594, 44.016] | 110.172 [109.766, 112.438] | 0.397 [0.389, 0.398] |
| cpp-whole-program-aot | 50.711 [50.609, 50.859] | 110.094 [109.781, 110.375] | 0.461 [0.459, 0.462] |

### category-edit

10,000 load requests per process, concurrency 16.

#### First valid health response

Absolute unit: ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.161 [38.909, 45.806] | 61.371 [59.414, 67.751] | 0.655 [0.638, 0.761] |
| cpp-typed-slot-interpreter | 43.595 [39.078, 45.464] | 61.670 [57.719, 67.758] | 0.669 [0.581, 0.770] |
| cpp-tiered-jit | 41.798 [39.044, 45.426] | 61.510 [59.883, 68.584] | 0.650 [0.633, 0.746] |
| cpp-trace-jit | 44.483 [39.028, 45.711] | 61.393 [59.240, 68.490] | 0.653 [0.635, 0.751] |
| cpp-whole-program-aot | 50.786 [47.945, 52.039] | 61.442 [59.034, 100.717] | 0.824 [0.476, 0.880] |

#### All paths ready

Absolute unit: ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 99.766 [94.532, 103.017] | 137.216 [135.511, 143.600] | 0.712 [0.695, 0.748] |
| cpp-typed-slot-interpreter | 99.729 [94.262, 102.052] | 137.038 [133.696, 146.267] | 0.704 [0.665, 0.756] |
| cpp-tiered-jit | 99.558 [95.393, 104.061] | 137.563 [135.660, 144.508] | 0.713 [0.695, 0.741] |
| cpp-trace-jit | 100.413 [94.213, 103.291] | 137.298 [135.304, 144.818] | 0.708 [0.686, 0.746] |
| cpp-whole-program-aot | 106.355 [105.569, 107.746] | 137.288 [135.140, 176.473] | 0.773 [0.602, 0.792] |

#### Sustained throughput

Absolute unit: responses/s.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 3881.784 [3264.008, 3917.829] | 3079.085 [2963.858, 3117.486] | 1.259 [1.062, 1.283] |
| cpp-typed-slot-interpreter | 3878.617 [3762.882, 3920.823] | 3075.982 [3037.318, 3116.196] | 1.258 [1.224, 1.279] |
| cpp-tiered-jit | 4044.283 [3749.153, 4105.381] | 3106.900 [3045.137, 3135.095] | 1.301 [1.200, 1.341] |
| cpp-trace-jit | 3854.561 [2060.161, 3891.463] | 3082.009 [2965.496, 3126.744] | 1.245 [0.695, 1.272] |
| cpp-whole-program-aot | 3939.968 [3858.636, 3954.262] | 3102.871 [2891.374, 3154.965] | 1.266 [1.238, 1.341] |

#### End-to-end p95 latency

Absolute unit: ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 4.674 [4.611, 5.759] | 9.015 [8.964, 9.264] | 0.519 [0.505, 0.640] |
| cpp-typed-slot-interpreter | 4.701 [4.650, 4.785] | 9.056 [8.959, 9.306] | 0.519 [0.507, 0.528] |
| cpp-tiered-jit | 4.644 [4.495, 4.905] | 8.918 [8.871, 9.003] | 0.518 [0.503, 0.550] |
| cpp-trace-jit | 4.837 [4.686, 26.444] | 9.024 [8.889, 9.129] | 0.536 [0.517, 2.897] |
| cpp-whole-program-aot | 4.656 [4.594, 4.798] | 8.910 [8.804, 9.264] | 0.522 [0.516, 0.530] |

#### CPU per validated response

Absolute unit: ms.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.325 [0.323, 0.334] | 0.302 [0.300, 0.307] | 1.077 [1.066, 1.105] |
| cpp-typed-slot-interpreter | 0.329 [0.327, 0.331] | 0.303 [0.299, 0.307] | 1.091 [1.073, 1.103] |
| cpp-tiered-jit | 0.339 [0.336, 0.344] | 0.298 [0.295, 0.303] | 1.138 [1.119, 1.158] |
| cpp-trace-jit | 0.331 [0.329, 0.338] | 0.302 [0.299, 0.307] | 1.100 [1.079, 1.118] |
| cpp-whole-program-aot | 0.320 [0.318, 0.325] | 0.297 [0.293, 0.301] | 1.078 [1.061, 1.095] |

#### Peak RSS through load

Absolute unit: MiB.

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.906 [43.766, 44.156] | 94.938 [94.766, 95.359] | 0.462 [0.461, 0.466] |
| cpp-typed-slot-interpreter | 43.148 [42.938, 43.422] | 95.141 [94.828, 95.500] | 0.454 [0.450, 0.456] |
| cpp-tiered-jit | 91.648 [90.125, 92.141] | 94.945 [94.672, 95.547] | 0.967 [0.943, 0.969] |
| cpp-trace-jit | 43.242 [43.125, 43.500] | 94.883 [93.922, 95.359] | 0.455 [0.453, 0.461] |
| cpp-whole-program-aot | 50.289 [50.219, 50.578] | 95.070 [94.844, 95.281] | 0.529 [0.528, 0.533] |

## Retained failure and next investigation

| Strategy | Workload | Round | Metric | VJ | Node | Ratio |
|---|---|---:|---|---:|---:|---:|
| cpp-trace-jit | category-edit | 10 | latencyP95Ms | 26.443792 | 9.129000 | 2.896680 |

The anomalous trace-JIT load lasts 4,853.989750 ms; the other nine VJ loads
last 2,569.727667–2,643.598625 ms. Its CPU per valid response is 0.337866 ms,
versus 0.328920–0.336589 ms in the other nine. The extra elapsed time is much
larger than the extra CPU. This motivates waiting-time attribution; it does not
identify SQLite, the client, scheduling or the execution backend as the cause.

The earlier fixed-upstream stage had an AOT write outlier. This stage has a
trace-JIT outlier instead. Neither an absent old outlier nor a different policy
label proves that the shared tail-latency problem was fixed. Do not retrofit
older diagnostic syscall traces onto this newly scored process.

Next: run the same write workload in a separately identified diagnostic stage,
observe client event-loop/GC behavior and server database/host scheduling, and
attribute the extra wall time before selecting the next performance change.
Diagnostic latency is not a corrected or replacement product score. In parallel,
the designed checkpoint I/O-error qualification remains necessary before any
normal-product WAL rollout. No new Rust implementation is warranted by this
successful C++ startup/throughput evidence.

## Reproduction and limitations

Build/source qualification is retained in
`docs/plan/evidence/cpp-cleanup-owner-five-products-2026-10-04/`.
Raw matrix, exact environments/commands and strict replay are retained in
`docs/plan/evidence/cpp-cleanup-owner-delete-performance-2026-10-04/`.
The completed controlled steps are `startup-acquisition`, `extended-acquisition`,
`independent-strict-startup-replay` and `independent-strict-final-replay`.
Use a fresh evidence directory for a new acquisition; never overwrite these
journals or execute copied historical rendering helpers against old publication
documents. Cold-source details are in
[the startup report](vj-cpp-cleanup-owner-startup-results-2026-10-04.md).

Valid-artifact warm startup, broader application/CPU-heavy workloads, other
platforms, full language conformance and complete storage failure/recovery gates
remain unqualified. The fixed application results do not establish those scopes.
No causal gain from the cleanup integration alone is claimed.
