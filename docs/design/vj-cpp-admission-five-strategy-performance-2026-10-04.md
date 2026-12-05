# Five-strategy C++ admission benchmark (2026-10-04)

Historical fixed-generation performance report. The acquisition directory
`docs/plan/evidence/cpp-admission-node-comparison-2026-10-04/` is absent from
this checkout; the figures below are retained reported results, not independently
reconstructed or current-product qualification. See the [current architecture](vj-current-architecture-2026-11-09.md)
for selected product routing and the [retirement record](../completed/vj-cpp-legacy-execution-retirement-2026-10-05.md)
for later scope.

The reported macOS ARM64 run comprised ten cohorts, 100 alternating VJ/Node
pairs, and 13 million validated responses across public reads and persisted
category edits. It used cold source execution, rollback-full SQLite, and Node
24.21.0. The report stated median cost ratios had to be at most 2.0 and
throughput ratios at least 0.5; individual failed pairs remained disqualifying.

| Strategy | Public-read throughput | Public-read p95 | Category-edit throughput | Category-edit p95 |
| --- | ---: | ---: | ---: | ---: |
| Native baseline | 1.167 | 0.984 | 1.178 | 0.642 |
| Typed-slot interpreter | 1.129 | 1.012 | 1.164 | 0.633 |
| Tiered JIT | 1.244 | 0.916 | 1.217 | 0.634 |
| Trace JIT | 1.116 | 1.029 | 1.032 | 0.783 |
| Whole-program AOT | 1.189 | 0.973 | 1.145 | 0.711 |

Ratios are VJ/Node; higher throughput and lower p95 are favorable. Five
individual p95 pairs reportedly failed: trace-JIT category-edit pairs 2, 3, 5,
7, and whole-program-AOT category-edit pair 5. The original report named native
baseline, typed-slot interpreter, and tiered JIT as having no individual
threshold failures and passing its median confidence gates in both workloads.
It reported no matched causal experiment for these results.

The recorded scope excludes cold-filesystem, valid-artifact startup, full
application differential parity, other platforms, and later binary
identities. Raw latency samples were not retained for independent percentile
reconstruction. Do not apply these measurements to the current product route.
