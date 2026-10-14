# C++ callable identity stage: five-strategy performance

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: scoped stage measured; overall language goal incomplete. No Rust source
was changed in this stage. All five implementation flags remain separate builds.

All guarded ReleaseFast builds passed. Ordinary imported callback, captured
closure transport, two-hop import, and alias shadowing passed in all five
products (20/20). The trace Debug suite passed 34/34 with assertions enabled.

## Equivalent ordinary workload

Each strategy completed ten alternating VJ/Node process pairs at concurrency 16,
10,000 valid responses per process, on 19 fixed populated public-read routes.
All 50 pairs qualified for ordinary cold-source execution, response bodies,
statuses, and required headers: one million valid responses in total. There was
no prepared path, cached-source override, or diagnostic tracing during timing.
CPU is process CPU per valid response; memory is end-of-load RSS. Ratios below
are medians of paired VJ/Node observations, not ratios of separate medians.

| Build flag | Ready time | All paths ready | Throughput | p95 | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 1.675 | 1.585 | 0.620 | 1.830 | 3.233 | 1.480 |
| cpp-typed-slot-interpreter | 1.494 | 1.411 | 0.663 | 1.753 | 1.716 | 0.930 |
| cpp-tiered-jit | 1.676 | 1.595 | 0.629 | 1.830 | 3.203 | 1.592 |
| cpp-trace-jit | 1.660 | 1.627 | 0.375 | 3.068 | 2.803 | 1.096 |
| cpp-whole-program-aot | 1.665 | 1.582 | 0.585 | 1.925 | 3.419 | 1.524 |

Typed passes all six sampled gates in this workload. Native, tiered, and AOT
fail CPU/response; trace fails throughput, p95, and CPU/response. This stage
repairs callable correctness; it does not establish a performance improvement
from that repair. Full authenticated/mutation/media/HTML application parity,
graceful lifecycle, and warm artifact startup remain incomplete. Passing a
public-read workload does not establish the full goal.

[Raw stage manifest, binary identities, absolute values, spread, and paired 95%
intervals](../plan/evidence/cpp-function-identity-five-stage-2026-10-01.json).
[Ordinary callable correctness](../plan/evidence/cpp-trace-function-identity-five-correctness-2026-10-01.json).

## Current remaining startup attribution

Three fresh, separate instrumented typed runs profiled 441 function-building
operations each. The largest individual function took 340–359 microseconds;
there is no observed single function that explains the remaining total startup
cost. Function timings are inclusive and cannot be added as exclusive costs.
The imported-function phase still includes work outside function-building
scopes, so its remainder is not yet attributed to type inference or allocation.
The checked-CFG lowering and typed-program setup are additional measured owners.
A replacement must account for validation, copy ownership, and liveness work
across these boundaries before removing them.

[Function attribution](../plan/evidence/cpp-current-checked-program-function-cost-2026-10-01.json).
[Phase attribution](../plan/evidence/cpp-current-checked-program-phase-cost-2026-10-01.json).

The next measurement must separate semantic lookup/type conversion, executable
instruction construction, and program validation/copy work. Repeated source
lookup and generic instantiation exist in source, but their share is currently
unknown; do not claim they are the dominant cause without that attribution.
