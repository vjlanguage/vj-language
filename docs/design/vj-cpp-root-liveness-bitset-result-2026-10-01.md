# C++ root liveness representation: verified stage result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented and scoped acceptance passed; overall language goal remains
incomplete. This stage modifies C++ only. Five flags retain separate builds.

## Confirmed bottleneck and implementation

Three instrumented ordinary-source runs placed root analysis at 7.923–7.942 ms
of 9.717–9.784 ms typed-program preparation, approximately 81% of that phase.
Copy/validation was 1.457–1.487 ms. The byte-per-slot set representation required
per-slot scans for successor union, transfer, and each root-map publication.

The implementation uses owned 64-bit membership words, word-wise dataflow union
and transfer, and ascending set-bit enumeration. It keeps fixed-point iteration,
phi edge uses, suspension behavior, slot identities, and heap-root filtering.
This adapts mechanisms found in [Go bitvec](https://go.dev/src/cmd/compile/internal/bitvec/bv.go)
and [LLVM BitVector](https://llvm.org/doxygen/classllvm_1_1BitVector.html).
No validation is removed.

Acceptance also uncovered and fixed a preexisting canonical-block-ID violation.
Reordered block tables caused successor union to read facts by table position
rather than block identity, omitting live roots. The failure was reproduced by
actual ValueStore collection. Tests cover successor SSA and local String roots.

## Correctness acceptance

- All five guarded ReleaseFast product builds passed.
- The assertion-enabled typed CTest suite passed 40/40, including set boundaries,
  phi/suspension/closure roots, host collection, and reordered-block regressions.
- Four ordinary callable/import fixtures per strategy passed, 20/20.
- Scoped C++ review approved implementation and regression tests.

[Reordered-root failure and final test log](../plan/evidence/cpp-reordered-block-root-regression-2026-10-01.json).
[Final five-product fixtures](../plan/evidence/cpp-root-liveness-final-five-correctness-2026-10-01.json).

## Ordinary-path controlled result

Ten alternating retained-before/final-after process pairs ran the fixed 19-path
populated public-read workload at concurrency 16, 10,000 valid responses per
process (200,000 total), with preparation profiling and startup tracing off.
The before product contains the same diagnostic plumbing with profiling off.
Both products use ordinary `vj run` cold-source execution and complete checking.
Cold source means no admitted executable image; filesystem caches were not
flushed, and this result does not claim cold physical storage.

Ready-time medians were 87.062 ms before and
85.613 ms after. The median paired after/before ratio was
0.962819 (95% bootstrap interval
0.930776–0.991779): approximately
3.7% lower startup time. Paired ratios differ
from the ratio of separate medians; both estimates are disclosed in the raw
record. Startup distributions overlap and the interval is fairly wide.

The final A/B also measured throughput ratio 0.9963 (about 0.4% lower), p95
ratio 1.0034 (about 0.3% higher), CPU/response ratio 1.0000, and RSS ratio
0.9989. These are reported differences, not an assertion of zero runtime
regression or a sustained-runtime optimization. Correct root publication is
mandatory. The earlier pre-identity-fix A/B had a 7.7% startup estimate; it is
historical and does not replace this final-version result.

[All A/B observations, absolute values, ranges, and paired intervals](../plan/evidence/cpp-root-liveness-final-ordinary-typed-ab-2026-10-01.json).

## Final five-strategy Node comparison

Each final strategy completed ten alternating VJ/Node pairs on the same fixed
19-path populated workload, c16, 10,000 valid responses per process: one million
valid responses across 50 pairs. Every pair qualified for ordinary source
execution and response status, body, and required headers. No prepared path,
cache override, or diagnostic tracing was used in timing runs.

VJ absolute medians:

| Build flag | Ready ms | All paths ms | Responses/s | p95 ms | CPU ms/response | RSS MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 95.381 | 101.345 | 9660.632 | 3.275 | 0.235 | 135.45 |
| cpp-typed-slot-interpreter | 84.046 | 88.799 | 10220.040 | 3.113 | 0.126 | 84.47 |
| cpp-tiered-jit | 95.908 | 101.918 | 9676.675 | 3.229 | 0.236 | 146.08 |
| cpp-trace-jit | 96.590 | 106.112 | 5763.071 | 5.444 | 0.206 | 101.59 |
| cpp-whole-program-aot | 95.769 | 102.066 | 8949.245 | 3.443 | 0.253 | 140.83 |

Paired VJ/Node median ratios:

| Build flag | Ready | All paths | Throughput | p95 | CPU/response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 1.587 | 1.506 | 0.631 | 1.820 | 3.177 | 1.465 |
| cpp-typed-slot-interpreter | 1.382 | 1.308 | 0.666 | 1.743 | 1.703 | 0.913 |
| cpp-tiered-jit | 1.603 | 1.524 | 0.632 | 1.806 | 3.154 | 1.604 |
| cpp-trace-jit | 1.609 | 1.587 | 0.376 | 3.053 | 2.765 | 1.117 |
| cpp-whole-program-aot | 1.582 | 1.518 | 0.583 | 1.934 | 3.412 | 1.515 |

Typed passes all six sampled gates. Native, tiered, and AOT still fail the
CPU/response gate. Trace still fails throughput, p95, and CPU/response. The
startup gain is not a solution to those runtime gaps.

[Stage manifest with flags, binary/source identities, both runtimes' absolute
values, ranges, and 95% paired intervals](../plan/evidence/cpp-root-liveness-final-five-stage-2026-10-01.json).
Artifacts are retained under `zig-out/performance/root-liveness-final-2026-10-01/`.

## Diagnostic result and limits

The final three separately instrumented runs place root analysis at
3.229–3.248 ms and total preparation at 5.036–5.060 ms, versus approximately
7.93/9.72 ms before. This local reduction is approximately 59% for root analysis;
it must not be described as a 59% end-to-end startup improvement.

[Before diagnostic](../plan/evidence/cpp-byte-root-liveness-preparation-diagnostic-2026-10-01.json).
[Final diagnostic](../plan/evidence/cpp-root-liveness-final-preparation-diagnostic-2026-10-01.json).

Full authenticated/mutation/media/HTML equivalence, graceful process shutdown,
and owned source-free warm artifacts remain unaccepted. The overall goal is
active. Continue investigating the remaining complete semantic/IR boundary and
confirmed runtime cost owners; do not switch implementation languages when this
C++ stage has a measured effect.
