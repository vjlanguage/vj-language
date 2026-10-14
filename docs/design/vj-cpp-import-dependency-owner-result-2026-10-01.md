# C++ imported dependency ownership: stage result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented and scoped acceptance passed. No statistically established
end-to-end startup improvement; the full goal remains incomplete. C++ only.

## Implementation and attribution

The dependency collector now consumes checked imported-definition identity via
`module_loader_resolve_imported_symbol_owner`. The redundant function-owner
collection/load pass is deleted. Namespace imports use their distinct owner
resolver. Deterministic sorting, deduplication, full semantic checking, and
module initialization ownership remain intact.

Three separately instrumented runs before and after retain 103 collection calls
per process. Mean collection time falls from 3.921 to 1.483 ms; enclosing
imported-function phase samples fall from 13.675–14.229 to 11.572–11.879 ms.
These inclusive diagnostic intervals are not end-to-end performance scores.

## Controlled ordinary startup

Ten alternating before/after pairs, 19 fixed populated public-read cases, c16,
10,000 valid responses per process (200,000 total), have all diagnostics off.
Before/after readiness medians are 80.244/80.978 ms; median paired ratio is
0.99715, with a 95% bootstrap interval of 0.98960–1.01018. The interval crosses
one. No startup gain is claimed. Throughput paired ratio is 1.00178; CPU per
response is 1.000; RSS is 0.99843. This stage corrects redundant graph work but
does not solve the remaining runtime or startup architecture costs.

[Controlled observations and intervals](../plan/evidence/cpp-import-dependency-owner-ordinary-ab-2026-10-01.json).

## Final five flags

All five guarded ReleaseFast builds pass. Six ordinary callable, namespace,
reexport, alias, and diamond-import fixtures per flag pass, 30/30. Scoped C++
review approved the final resolver and redundant-pass removal.

Each strategy has ten fresh alternating VJ/Node pairs on the same ordinary
source path, 19 fixed populated public-read cases, c16, and 10,000 validated
responses per process: one million valid responses total. Each response passes
status, body, and required-header checks. No prepared path, cache override, or
diagnostic tracing is used. Cold source excludes executable artifact admission;
filesystem caches are not flushed. These comparisons are acceptance scores,
not before/after improvement estimates.

Paired VJ/Node median ratios:

| Build flag | Ready | All paths | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-typed-slot-interpreter | 1.373 | 1.303 | 0.671 | 1.734 | 1.689 | 0.949 |
| cpp-native-baseline | 1.493 | 1.426 | 0.633 | 1.819 | 3.161 | 1.483 |
| cpp-tiered-jit | 1.568 | 1.502 | 0.641 | 1.783 | 3.134 | 1.574 |
| cpp-trace-jit | 1.561 | 1.542 | 0.382 | 2.999 | 2.730 | 1.092 |
| cpp-whole-program-aot | 1.546 | 1.492 | 0.592 | 1.918 | 3.349 | 1.527 |

The [stage manifest](../plan/evidence/cpp-import-dependency-owner-five-stage-2026-10-01.json)
contains both runtimes' absolute values, ranges, confidence intervals, flags,
source and binary identities, and raw evidence links. Retained products and
raw logs are under `zig-out/performance/ir-graph-assembly-2026-10-01/`.

Typed passes the six sampled gates. Native, tiered, and AOT still fail CPU per
response; trace fails throughput, p95, and CPU per response. Complete application
parity, graceful process shutdown, and source-free warm startup remain unaccepted.
Older stage results belong to their recorded revisions.

## Next decision

The original large IR phase included owner rediscovery already removed by prior
stages. This smaller cleanup does not justify claiming a direct-CFG producer
will close the remaining gap. Further work must quantify the complete semantic
fact publication boundary and runtime CPU owners. Preserve complete pre-side-effect
checking and select representation changes from current attribution and coverage.

[Design and mature implementation reference](vj-cpp-import-dependency-owner-decision-2026-10-01.md).
