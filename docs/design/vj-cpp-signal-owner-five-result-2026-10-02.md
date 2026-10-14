# C++ Signal-Owner Pipeline: Five-Strategy Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope and identity

All five C++ build flags completed ReleaseFast builds from 7,269 frozen source files. The ordinary `vj run vjblog/api.vj` source path ran 19 fixed public-read routes at concurrency 16, with ten alternating VJ/Node pairs per strategy and 10,000 validated response bodies and headers per process. Total: 50 qualified pairs, 100 processes, and 1,000,000 validated load responses. Startup/tier tracing and profiling were disabled. Source and retained binary SHA-256 identities were verified before and after measurement. Rust was not modified.

Every measured VJ and Node process exited normally with code 0, no terminating signal and no forced termination. Each C++ strategy also passed the ordinary-command pending-handler lifecycle cases with repeated SIGTERM: full checked query response and client abort, successful source continuation after awaited database close, normal exit and port release. The admission marker precedes SQL submission and does not independently establish native query-start timing.

## Absolute VJ medians

| Strategy | Ready ms | All paths ms | Requests/s | p95 ms | CPU ms/response | End RSS MiB |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 63.1197 | 68.7895 | 8643.1488 | 3.6746 | 0.1480 | 77.4141 |
| cpp-typed-slot-interpreter | 50.9772 | 55.8558 | 10287.9346 | 3.1088 | 0.1260 | 50.8047 |
| cpp-tiered-jit | 63.2769 | 68.8291 | 8664.1516 | 3.6630 | 0.1570 | 81.8438 |
| cpp-trace-jit | 63.5258 | 68.6869 | 8098.1922 | 3.9236 | 0.1540 | 66.7500 |
| cpp-whole-program-aot | 63.3443 | 68.6267 | 8554.2616 | 3.6644 | 0.1630 | 87.2188 |

Each strategy has its own paired Node samples. Full absolute distributions, bootstrap intervals, workload/environment metadata and process output are preserved in the raw JSON files. End RSS is not peak memory.

## Paired VJ/Node median ratios

| Strategy | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.0448 | 1.0171 | 0.5672 | 2.0469 | 1.9733 | 0.8342 |
| cpp-typed-slot-interpreter | 0.8620 | 0.8413 | 0.6711 | 1.7437 | 1.6821 | 0.5473 |
| cpp-tiered-jit | 1.0374 | 1.0156 | 0.5658 | 2.0412 | 2.1216 | 0.8851 |
| cpp-trace-jit | 1.0536 | 1.0197 | 0.5291 | 2.1907 | 2.0600 | 0.7231 |
| cpp-whole-program-aot | 1.0545 | 1.0270 | 0.5573 | 2.0556 | 2.1959 | 0.9527 |

Time and resource ratios must not exceed 2.0; throughput must not fall below 0.5. Typed-slot passes these measured cold-source public-read gates. Native fails p95. Tiered, trace and AOT fail p95 and CPU/response. One passing metric does not compensate for another failure.

## Typed-slot distributions

| Metric | VJ median | Node median | Paired ratio | Ratio 95% bootstrap interval |
|---|---:|---:|---:|---|
| timeToReadyMs | 50.9772 | 59.4671 | 0.8620 | 0.8361–0.8729 |
| timeToAllPathsReadyMs | 55.8558 | 66.2587 | 0.8413 | 0.8327–0.8517 |
| throughputRequestsPerSecond | 10287.9346 | 15323.7173 | 0.6711 | 0.6671–0.6733 |
| latencyP95Ms | 3.1088 | 1.7864 | 1.7437 | 1.7364–1.7502 |
| cpuMsPerValidatedResponse | 0.1260 | 0.0750 | 1.6821 | 1.6800–1.7027 |
| rssBytesAtEnd | 50.8047 | 92.7812 | 0.5473 | 0.5453–0.5734 |

The RSS row is expressed in MiB. Other units follow the metric names. Intervals use the harness deterministic percentile bootstrap with 10,000 samples.

## Interpretation and remaining work

The current ordinary C++ path preserves the direct checked-source-to-CFG pipeline and now connects standalone POSIX signal delivery to owner-thread graceful HTTP drain. The cold public-read startup target remains satisfied. Typed-slot still consumes roughly 1.68 times Node CPU per validated response and supplies roughly 0.67 times its throughput. These are measured differences; current evidence does not partition their causes across execution, values, scheduling, transport and database work.

The prior direct-source sweep used binaries without this signal owner and recorded typed-slot throughput ratio 0.6350 and CPU ratio 1.7786. This sweep records 0.6711 and 1.6821. Separate sequential sweeps do not isolate the signal change as the cause; neither a causal speedup nor a regression may be inferred from those ratios alone.

The full goal remains incomplete: valid-artifact hot startup, authenticated writes, media, peak memory, long-run behavior, failure cleanup and Windows console shutdown lack acceptance evidence. This stage does not establish general application parity or complete lifecycle semantics. Current request-level attribution on the retained revision is the next performance investigation before another engine redesign.

## Evidence and reproduction

Retained binaries: `zig-out/performance/cpp-signal-owner-five-2026-10-02/<strategy>/bin/`. Each build uses its explicit `-Dcpp-solution=<strategy>` flag and `-Doptimize=ReleaseFast`. The build and comparison scripts enforce frozen source and retained binary identities. Performance comparison requires normal exit for every row.

- [All metrics, identities and lifecycle rows](../plan/evidence/cpp-signal-owner-five-2026-10-02-result.json)
- [Build flags and binary SHA-256](../plan/evidence/cpp-signal-owner-five-2026-10-02-builds.json)
- [Frozen source identities](../plan/evidence/cpp-signal-owner-five-2026-10-02-source-identities.json)
- [All-five pending-handler lifecycle results](../plan/evidence/cpp-signal-owner-five-2026-10-02-lifecycle-result.json)
- [Build reproduction](../plan/evidence/cpp-signal-owner-five-2026-10-02-build_five.py)
- [Lifecycle reproduction](../plan/evidence/cpp-signal-owner-five-2026-10-02-lifecycle_five.py)
- [Performance reproduction](../plan/evidence/cpp-signal-owner-five-2026-10-02-compare_five.py)
