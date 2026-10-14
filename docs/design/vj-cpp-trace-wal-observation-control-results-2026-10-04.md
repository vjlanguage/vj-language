# Trace-JIT WAL observation-control results

Status: complete acquisition, independent replay and raw final-state archival. Scope: the fixed retained C++ product on ARM64/macOS. This is an observation experiment, not overall product acceptance.

## Fixed comparison

Three ABBA cycles alternate ordinary execution and combined client/request/database diagnostics. Twelve blocks contain two alternating VJ/Node pairs each, covering both runtime orders: 48 application processes, 480,000 validated category edits, concurrency 16. Both modes use identical retained trace-JIT binaries, WAL/FULL/NORMAL and the fixed Node v24.21.0 synchronous SQLite comparator. Source caching is disabled. All application processes exit normally.

Independent replay authenticates every acquisition input and all 24 process pairs. Observed percentiles are independently reconstructed from complete request spans; ordinary percentiles are authenticated producer-reported values because that mode retains no raw request spans. Resource and readiness contracts and exact mutation state are checked. Instrumented results cannot qualify ordinary-product performance.

## Absolute observations

Values are median [minimum, maximum] across twelve application processes per row. CPU covers the measured server load interval; RSS is peak through load. The table is descriptive, with no causal confidence claim.

| Mode / runtime | p95 (ms) | Load duration (ms) | Server CPU (ms) | Peak RSS (bytes) |
|---|---:|---:|---:|---:|
| Ordinary / VJ | 2.593 [2.461, 2.791] | 1503.027 [1460.384, 1529.844] | 1719.238 [1683.443, 1743.355] | 47431680 [47202304, 47726592] |
| Ordinary / Node | 4.190 [4.153, 4.249] | 1507.026 [1494.977, 1558.496] | 1505.258 [1479.810, 1537.950] | 102981632 [99844096, 105627648] |
| Observed / VJ | 2.601 [2.533, 2.710] | 1503.724 [1480.587, 1552.769] | 1734.255 [1716.444, 1767.501] | 51068928 [50724864, 51380224] |
| Observed / Node | 4.188 [4.150, 4.260] | 1506.537 [1492.564, 1549.859] | 1504.082 [1481.549, 1553.507] | 105283584 [100171776, 105758720] |

## Every paired p95 result

All pairs remain visible. A fresh nonfailure does not repair an earlier failure. No pair in this capture exceeds the twofold p95 gate.

| Block | Mode | Pair | VJ p95 (ms) | Node p95 (ms) | VJ / Node | Exceeds 2x |
|---|---|---:|---:|---:|---:|---|
| block-01-ordinary | Ordinary | 1 | 2.583583 | 4.201458 | 0.614925 | No |
| block-01-ordinary | Ordinary | 2 | 2.490625 | 4.169833 | 0.597296 | No |
| block-02-observed | Observed | 1 | 2.688958 | 4.172208 | 0.644493 | No |
| block-02-observed | Observed | 2 | 2.622042 | 4.256541 | 0.616003 | No |
| block-03-observed | Observed | 1 | 2.709542 | 4.202792 | 0.644700 | No |
| block-03-observed | Observed | 2 | 2.542750 | 4.202166 | 0.605105 | No |
| block-04-ordinary | Ordinary | 1 | 2.791000 | 4.228834 | 0.659993 | No |
| block-04-ordinary | Ordinary | 2 | 2.663500 | 4.200583 | 0.634079 | No |
| block-05-ordinary | Ordinary | 1 | 2.624750 | 4.207834 | 0.623777 | No |
| block-05-ordinary | Ordinary | 2 | 2.461375 | 4.152625 | 0.592727 | No |
| block-06-observed | Observed | 1 | 2.707458 | 4.167667 | 0.649634 | No |
| block-06-observed | Observed | 2 | 2.541458 | 4.195333 | 0.605782 | No |
| block-07-observed | Observed | 1 | 2.643208 | 4.192334 | 0.630486 | No |
| block-07-observed | Observed | 2 | 2.538750 | 4.259625 | 0.596003 | No |
| block-08-ordinary | Ordinary | 1 | 2.682250 | 4.248917 | 0.631279 | No |
| block-08-ordinary | Ordinary | 2 | 2.651000 | 4.217958 | 0.628503 | No |
| block-09-ordinary | Ordinary | 1 | 2.602375 | 4.180208 | 0.622547 | No |
| block-09-ordinary | Ordinary | 2 | 2.536625 | 4.163417 | 0.609265 | No |
| block-10-observed | Observed | 1 | 2.623959 | 4.183167 | 0.627266 | No |
| block-10-observed | Observed | 2 | 2.544458 | 4.150250 | 0.613085 | No |
| block-11-observed | Observed | 1 | 2.580209 | 4.180333 | 0.617226 | No |
| block-11-observed | Observed | 2 | 2.532916 | 4.155792 | 0.609491 | No |
| block-12-ordinary | Ordinary | 1 | 2.565625 | 4.153708 | 0.617671 | No |
| block-12-ordinary | Ordinary | 2 | 2.506916 | 4.165250 | 0.601864 | No |

## Interpretation and next decision

The capture does not show the combined diagnostics suppressing a large p95 tail. It also cannot rule out observer effects under other conditions, separate client from server observation, or prove rare failures have disappeared. The sealed comparison retains its three trace-JIT/WAL failures, including the 5.459611 ratio, and its AOT/DELETE failure. Their causes remain unknown.

Repeating the same short cohorts now has diminishing diagnostic value. Investigate sustained execution and prior-load effects with bounded observation before selecting another C++ runtime rewrite. Preserve the same work and durability contracts, retain temporal windows and every failed request, and disclose workload scale changes. Longer runs require an explicit bounded observation design: the existing full-task ledger has finite capacity and must never be silently truncated or accepted as complete. A longer load must not dilute an intermittent tail into a single aggregate percentile. No current evidence identifies JIT, GC, SQLite or scheduling as the cause of the earlier failures.

Default-product selection, installed/packaged execution, public execution surfaces and valid-artifact startup remain separate incomplete production-cutover obligations. No Rust code changed.

## Provenance

Evidence: `docs/plan/evidence/cpp-trace-wal-observation-control-2026-10-04/`. Acquisition, replay and archival completed with terminal zero exits, unchanged reviewed drivers and verified owned process-group retirement. Twelve final block database states and sidecars are byte-preserved and verified through separate copies; they are not archives of all 48 individual process states. No product or fixture storage was deleted.

Replay summary SHA-256: `28f0281ea5a22fb6e854ab37ef22906111f4388e65a0c19fae0fa3b5c6df5725`.
Archive manifest SHA-256: `94d0c6cad36ee9e20584e3d80923d86aa37208bcd9cb4878e7d7aed94a4579eb`.
