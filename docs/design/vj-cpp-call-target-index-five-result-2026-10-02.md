# C++ Call Target Index: Five-Strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: current-revision equivalent public-read benchmark; full goal incomplete.

All five ReleaseFast strategies were built sequentially with `-Dcpp-solution`
flags and retained as immutable binary snapshots. Each completed ten alternating
VJ/Node pairs at concurrency 16, with 10,000 validated requests per process and
the fixed 19-path populated public-read workload. All 1,000,000 measured
responses passed status, body, and header qualification. Runs used ordinary
`vj run vjblog/api.vj` with cold source policy and profiler/trace output disabled.
Rust code and Cargo were untouched.

## Paired median VJ / Node ratios

| Strategy | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 1.3532 | 1.2982 | 0.6699 | 1.7043 | 2.0068 | 1.1560 |
| cpp-typed-slot-interpreter | 1.1449 | 1.1008 | 0.6978 | 1.6682 | 1.6351 | 0.7601 |
| cpp-tiered-jit | 1.3331 | 1.2806 | 0.6524 | 1.7573 | 3.0739 | 1.2808 |
| cpp-trace-jit | 1.3453 | 1.3482 | 0.3830 | 2.9838 | 2.7297 | 0.9081 |
| cpp-whole-program-aot | 1.3379 | 1.2885 | 0.5998 | 1.8750 | 3.3108 | 1.3432 |

Absolute observations, min/max, bootstrap 95% intervals, environment, source
hashes, build commands, binary hashes, and qualified pair records are preserved
in the [result manifest](../plan/evidence/cpp-call-target-index-five-result-2026-10-02.json)
and its per-strategy evidence files. Each metric is evaluated independently;
throughput must be at least 0.5 and cost/latency metrics at most 2.

Typed-slot has the best observed overall balance in this workload. Its sampled
core metrics fall within the initial threshold; this does not establish full
application or language acceptance. Native CPU is near and slightly above the
threshold. Tiered and AOT CPU exceed it. Trace throughput, p95, and CPU fail it.

This run includes recent lifecycle ownership fixes as well as the call-target
index. Do not attribute its difference from historical runs solely to that
index. The [controlled comparison](vj-cpp-call-target-index-result-2026-10-02.md)
is the evidence isolating that change.

## Remaining acceptance

Full authenticated/mutation/media/HTML application equivalence, warm artifact
startup, peak RSS, long-running stability, and signal-driven graceful cleanup
remain unverified. C++ processes still terminate by SIGTERM in this run family.
The frontend still builds generic IR before checked CFG; direct generation is
unimplemented. Whole-language regression checks for this exact revision remain
incomplete. These results establish continued effectiveness of C++ work and do
not justify entering the Rust fallback.

Reproduction scripts and immutable binaries are retained in
`zig-out/performance/cpp-call-target-index-five-2026-10-02`.
