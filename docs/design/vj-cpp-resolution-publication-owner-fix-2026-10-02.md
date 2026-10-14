# Shared Module Resolution Publication Owner

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: correctness repair; no performance improvement claimed.

Current Debug module regression aborted in libc++ unordered-map rehash while
a background source hydration worker accessed the shared interface loader.
`VJModuleResolutionCache::paths` and `canonical_paths` were read and mutated
without synchronization. Parallel workers have independent arenas and loaders,
but resolve interface identities through the shared loader, so independent
worker ownership did not protect these two tables.

The cache now owns one mutex covering both tables and the path-resolution
publication operation. Paths are copied to caller buffers before unlock.
Resolver configuration is immutable; source-implementation publication uses
its own existing ownership boundary. Scoped review found no resolver reentry
or source-implementation lock acquisition from this operation. Cold filesystem
resolution is serialized per loader; its performance effect is unmeasured.
Loader destruction while workers remain active is outside this repair.

The existing distinct-owner hydration regression now uses 32 workers to force
table growth. The patched Debug frontend/IR/module suite passed, and ten
additional complete Debug module-suite executions passed. This is repeated
regression evidence, not TSAN proof of all loader state.

[Repeated module evidence](../plan/evidence/cpp-resolution-owner-stress-2026-10-02.json).

The prior five-strategy immutable binaries passed 55 ordinary command binding/
lambda checks and 10 builtin ownership checks. Those binaries precede this
mutex repair. Their performance results remain evidence for those retained
versions and must not be presented as current-source results after this fix.
Rust sources were untouched. Full goal acceptance remains incomplete.

The same five named frontend/IR/module regression targets passed ReleaseFast
after the 32-worker test expansion. Debug and ReleaseFast logs are retained as
`cpp-resolution-owner-debug-regression-2026-10-02.log` and
`cpp-resolution-owner-releasefast-regression-2026-10-02.log` under
`docs/plan/evidence`. Product performance retesting remains pending.

## Current revision performance check

Ten counterbalanced typed-slot pairs compared the immutable preceding five-
strategy typed-slot binary with the mutex-fixed revision containing additional
diagnostic scopes. Profiling and trace output were disabled. The fixed 19-path
workload validated 10,000 requests per process at concurrency 16; all 200,000
measured responses qualified. This compares complete revisions and does not
isolate the mutex.

| Metric | Prior median | Current median | Paired current/prior | 95% interval |
| --- | ---: | ---: | ---: | --- |
| timeToReadyMs | 68.163687 | 67.558000 | 0.985522 | 0.920421–1.030663 |
| timeToAllPathsReadyMs | 75.773979 | 75.089396 | 0.986356 | 0.921480–1.016790 |
| throughputRequestsPerSecond | 10565.816249 | 10527.554067 | 0.998574 | 0.992708–1.020634 |
| latencyP95Ms | 3.006583 | 3.019875 | 1.001286 | 0.994910–1.005795 |
| cpuMsPerValidatedResponse | 0.123000 | 0.123000 | 1.000000 | 0.988189–1.008197 |
| rssBytes | 70909952.000000 | 70221824.000000 | 0.991438 | 0.989733–0.992356 |

Startup, throughput, p95, and CPU intervals include no change. End RSS decreased
in this run family; the cause is not established and this is not peak memory.
No performance regression in the core timing/CPU metrics was detected within
these intervals, but this does not prove absence of all regressions. Node ratios
and other strategies were not remeasured for this revision.

[Raw revision comparison](../plan/evidence/cpp-resolution-owner-current-comparison-2026-10-02.json).
