# C++ bound namespace ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Measured diagnosis and design

The previous function-symbol ownership repair left namespace module consumers resolving paths repeatedly after binding. Three full-source no-listen compilation diagnostics recorded 3,119 ready-module owner resolutions costing 30.57–31.72 ms. These diagnostics preserve the application source graph but are not startup benchmarks.

A competing hypothesis was rejected: semantic-to-IR type conversion, expression-type queries, and type retention together used less than 1 ms across three diagnostics. Although type retention has linear membership scans and per-element resizing, it does not explain the current IR phase. No production optimization of that minor cost was added.

Namespace import binding now publishes the loaded module's canonical `resolved_path`. A namespace consumer with a ready module and matching canonical identity reads the compilation-owned checked graph directly. Source implementation precedence is preserved, including readonly loader views. Missing checked graph identity is an error. Unresolved bindings and conflicting path payloads retain import resolution responsibility. Full static checking remains enabled. No Rust source was modified.

This adapts identity consumption demonstrated by [Go objects and imported packages](https://go.dev/src/go/types/object.go) and [Rust definition identity](https://rustc-dev-guide.rust-lang.org/hir.html). Canonical identity belongs to import binding; later semantic and lowering consumers do not rediscover it from the filesystem. The borrowed identity lifetime is the loaded module's existing compilation-session lifetime. No new cache, benchmark selector, or alternate execution lane was added.

## Correctness

The focused module-owner test passes canonical namespace identity with a file absent from disk, missing graph rejection, interface/source precedence, and readonly-view source preference. Existing imported-definition checks also remain in that fixture. C++ review found no blocking issue; its requested missing-graph and source-precedence cases were added. Product build and scoped `git diff --check` passed.

## Evidence

- [Namespace compilation attribution](../plan/evidence/cpp-namespace-owner-cost-attribution-2026-10-01.json)
- [Rejected type-cost hypothesis](../plan/evidence/cpp-ir-type-cost-attribution-2026-10-01.json)
- [Production delta](../plan/evidence/cpp-bound-namespace-owner-change-2026-10-01.patch)
- [Build identities](../plan/evidence/cpp-bound-namespace-owner-build-identities-2026-10-01.json)

All diagnostic source instrumentation was removed before the candidate product build. The initial A/B attempt overlapped focused-test compilation and is explicitly rejected for performance conclusions in the preserved diagnostic evidence. The admitted A/B run was started after both processes were terminal.

## Uninstrumented cold-source startup A/B

Ten alternating pairs per concurrency ran ordinary `vj run vjblog/api.vj` with 300 validated responses per observation and Node controls. Both builds use eager IR and typed-slot execution. Historical `eager`/`reachable` driver labels refer to baseline/candidate; the evidence records this mapping.

| Concurrency | Baseline ready ms | Candidate ready ms | Paired candidate/baseline | Paired 95% interval | Candidate/Node | Candidate/Node 95% interval |
|---|---:|---:|---:|---|---:|---|
| 1 | 143.085 | 112.827 | 0.787 | 0.764–0.800 | 1.851 | 1.830–1.883 |
| 4 | 140.923 | 111.230 | 0.788 | 0.770–0.822 | 1.824 | 1.772–1.879 |
| 16 | 140.697 | 109.687 | 0.776 | 0.769–0.790 | 1.814 | 1.800–1.873 |

All ten candidate/Node readiness ratios per concurrency were below 2; confidence interval upper bounds were also below 2. This passes the sampled-workload cold-source readiness gate for this build. Complete application differential parity, other strategies at this new stage, and valid-artifact warm startup remain unverified. The 300-response run does not prove sustained-runtime acceptance.

- [Admitted controlled comparison](../plan/evidence/cpp-bound-namespace-owner-typed-ab-2026-10-01.json)
- [Rejected compilation-overlap run](../plan/evidence/cpp-bound-namespace-owner-typed-ab-confounded-diagnostic-2026-10-01.json)

## Ten-round load confirmation

Concurrency 16, 10,000 requests per runtime per pair, ten alternating VJ/Node pairs, ordinary source path, no tracing: all 200,000 measured responses validated.

| Metric | VJ median | Node median | VJ/Node median | Ratio 95% interval | Harness gate |
|---|---:|---:|---:|---|---|
| timeToReadyMs | 114.106979 | 60.229646 | 1.896 | 1.865–1.942 | Pass |
| timeToAllPathsReadyMs | 115.280125 | 62.149604 | 1.852 | 1.814–1.896 | Pass |
| throughputRequestsPerSecond | 10748.435431 | 17259.094465 | 0.623 | 0.619–0.626 | Pass |
| latencyP95Ms | 2.280374 | 1.587646 | 1.439 | 1.432–1.441 | Pass |
| cpuMsPerValidatedResponse | 0.123000 | 0.067000 | 1.842 | 1.836–1.856 | Pass |
| rssBytesAtEnd | 89120768.000000 | 98500608.000000 | 0.905 | 0.901–0.911 | Pass |

Units: readiness and p95 are milliseconds, CPU is milliseconds per validated response, RSS is bytes, throughput is responses per second. The raw evidence includes all observations, absolute ranges, quartiles, and confidence intervals. The sampled workload still excludes full application differential acceptance and warm valid-artifact startup. No overall goal completion is claimed.

- [Load-confirmation evidence](../plan/evidence/cpp-bound-namespace-owner-typed-c16-10000-2026-10-01.json)

## Post-repair diagnostic

A separate traced run (not a benchmark) recorded `semantic.analysis` 29.153 ms, `source.interface-prepare` 28.433 ms, `ir.generate` 19.022 ms, `cpp.checked-program-lowering` 6.577 ms, `cpp.typed-program-setup` 10.328 ms. Semantic/interface scopes overlap and must not be added. Further gains must be established by new operation attribution; full application initialization remains incompletely attributed.

- [Post-repair trace](../plan/evidence/cpp-bound-namespace-owner-current-startup-phase-2026-10-01.json)
