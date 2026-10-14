# C++ typed-slot public-read workload coverage

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Contract and limits

The workload extends the original three routes to 19 fixed requests: pagination and out-of-range page normalization, published/hidden/absent posts, published/absent pages, year/month archives with expected 404 errors, feed, search, categories, and tags. Both C++ VJ and Node Express were validated against the independent literal populated-response oracle. These are specific request cases, not every parameter or all API semantics. Authentication, mutation, media, HTML, and complete lifecycle equivalence remain outside this result.

One correctness sweep completed 190 responses per runtime. The uninstrumented load sweep used ten alternating pairs, concurrency 16, 10,000 requests per runtime per pair. All 200,000 measured responses validated status, body, and relevant headers. Both applications used the fixed populated-response-contract-v2 dataset. The ordinary C++ command was `vj run vjblog/api.vj`; this measurement disabled artifacts/caches to isolate cold-source compilation. Build identity is the namespace-owner candidate recorded in the [identity evidence](../plan/evidence/cpp-bound-namespace-owner-build-identities-2026-10-01.json).

## Measured results

| Metric | VJ median | Node median | VJ/Node median | Ratio 95% interval | Harness gate |
|---|---:|---:|---:|---|---|
| timeToReadyMs | 113.178334 | 59.664958 | 1.913 | 1.791–1.947 | Pass |
| timeToAllPathsReadyMs | 118.229542 | 66.573562 | 1.781 | 1.685–1.813 | Pass |
| throughputRequestsPerSecond | 10067.854762 | 14865.711837 | 0.676 | 0.674–0.678 | Pass |
| latencyP95Ms | 3.155645 | 1.829438 | 1.727 | 1.723–1.730 | Pass |
| cpuMsPerValidatedResponse | 0.128000 | 0.076000 | 1.671 | 1.656–1.697 | Pass |
| rssBytesAtEnd | 89694208.000000 | 97107968.000000 | 0.923 | 0.917–0.960 | Pass |

All sampled metrics pass the initial gate. Raw files record ranges, quartiles, absolute intervals, and each observation. This broader workload has its own result; it must not reuse the three-route throughput baseline. Units are milliseconds for readiness/p95, milliseconds per response for CPU, bytes for RSS, and responses/s for throughput.

## Product artifact boundary

Current C++ CLI source (`src/main.cpp`) forces legacy execution caches off for C++ builds, rejects legacy bytecode/startup images, and returns from checked C++ execution before legacy bytecode publication. The C++ strategies currently have no owned source-free artifact format. Therefore, a second process using the same files is not valid-artifact warm startup. Warm-artifact acceptance requires a C++ checked-program artifact design and implementation, not enabling legacy cache switches or relabeling repeated source runs. This source finding does not prove a hot-startup performance result.

## Evidence and reproduction

- [Correctness sweep](../plan/evidence/cpp-bound-namespace-owner-typed-public-read-correctness-2026-10-01.json)
- [Ten-round expanded workload](../plan/evidence/cpp-bound-namespace-owner-typed-public-read-c16-10000-2026-10-01.json)

Use the ordinary benchmark script with `BENCHMARK_VJBLOG_LANE=source`, `BENCHMARK_COMPARE_NODE=1`, `BENCHMARK_ROUNDS=10`, `BENCHMARK_CONCURRENCIES=16`, `BENCHMARK_REQUESTS=10000`, and the 19 paths recorded in `workload.paths` as comma-separated `BENCHMARK_WORKLOAD_PATHS`. Set the matching candidate `VJ_ARTIFACT_ROOT` and a fresh `BENCHMARK_OUTPUT`.

## Ordinary default-command confirmation after progress publication

The first default-lane sweep validated responses but qualified zero pairs because stdout buffering hid execution-path evidence. Its metrics remain Unknown in the raw file. The CLI now flushes its existing parsing banner before compilation; no benchmark-specific branch or classification relaxation was added. C++ review approved this change. Startup timing includes that flush.

A fresh default-lane run used `vj run vjblog/api.vj` without source-lane cache overrides or startup tracing, ten alternating pairs, 19 paths, concurrency 16, and 10,000 requests per runtime per pair. All 200,000 responses validated and all ten pairs qualified as source-compiled through actual CLI output. This confirms the normal current C++ command; it is still source compilation, not warm-artifact execution.

| Metric | VJ median | Node median | VJ/Node median | Ratio 95% interval | Gate |
|---|---:|---:|---:|---|---|
| timeToReadyMs | 134.362313 | 60.265979 | 2.215 | 2.168–2.309 | Fail |
| timeToAllPathsReadyMs | 139.396708 | 67.340188 | 2.052 | 2.012–2.134 | Fail |
| throughputRequestsPerSecond | 10004.658155 | 14895.241878 | 0.672 | 0.669–0.673 | Pass |
| latencyP95Ms | 3.178187 | 1.829104 | 1.737 | 1.731–1.743 | Pass |
| cpuMsPerValidatedResponse | 0.128000 | 0.076500 | 1.671 | 1.662–1.684 | Pass |
| rssBytesAtEnd | 89530368.000000 | 97255424.000000 | 0.919 | 0.917–0.956 | Pass |

- [Default command: admitted measurement](../plan/evidence/cpp-ordinary-default-typed-public-read-c16-10000-2026-10-01.json)
- [Earlier default sweep: unverified path, rejected](../plan/evidence/cpp-bound-namespace-owner-typed-default-public-read-c16-10000-2026-10-01.json)
- [Default build identity](../plan/evidence/cpp-ordinary-default-typed-build-identity-2026-10-01.json)
- [Progress publication delta](../plan/evidence/cpp-source-progress-publication-change-2026-10-01.patch)
