# C++ demand-loaded native compiler results (2026-10-03)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Dated performance report. The acquisition archives cited
> by the original report are unavailable in this checkout. Treat its numeric
> results as reported historical measurements, not independently reproduced
> evidence or a current-source baseline.

## Reported result

The October 2026 report described ten alternating predecessor/new pairs for
three C++ compilation strategies on an Apple M4 host. It reported 17–21% faster
health readiness after demand-loading the native compiler, without a sustained
execution speedup. Native and tiered throughput/CPU intervals crossed the
baseline. Short-load and extended AOT controls reported throughput regressions;
first-use compilation absorbed additional cost. Public-read CPU was reported at
1.60–1.72 times Node and throughput at 0.74–0.83 times Node.

The report explicitly stated that application artifacts were disabled, OS
filesystem cache was not flushed, and the runs were not physical cold-disk
measurements. It also stated that startup tails and some short-load gates failed.
These results do not establish current performance or completion of the wider
language goal.

## Evidence boundary and current owners

The original comparison archives under `docs/plan/evidence/` are unavailable in
this checkout. The former detailed tables, source manifests, command records,
and phase breakdowns therefore cannot be independently checked here. The
reported values above remain attributed to the dated report.

- Current product routing: [current architecture](vj-current-architecture-2026-11-09.md)
- Implementation history: [native compiler ownership record](vj-cpp-native-codegen-owner-2026-10-03.md)
- Current aggregate performance status: [mainstream scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md)

The implementation owner and historical measurement report answer different
questions. No benchmark acceptance is inferred from source ownership or from
this retained historical summary.
