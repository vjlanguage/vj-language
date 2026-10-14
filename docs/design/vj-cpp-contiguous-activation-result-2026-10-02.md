# Contiguous Activation Storage: Verified Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented and measured on the sampled public-read workload; overall goal incomplete.

## Change and ownership

The C++ typed interpreter replaces five independently backed vectors with one zero-initialized, aligned allocation per nonempty activation. Slots, locals, cells, and initialization flags remain separate views. Empty regions previously required no allocation; this is not a claim that every old frame allocated five times. Frames retain their storage during suspension, and moving the activation vector preserves backing addresses. Rust code was not modified.

The design borrows locality and frame ownership principles from [CPython frame documentation](https://github.com/python/cpython/blob/main/InternalDocs/frames.md). It does not implement a shared thread stack. See [the decision](vj-cpp-contiguous-activation-decision-2026-10-02.md).

## Controlled before/after comparison

Ten alternating pairs, 10,000 requests per process, concurrency 16, 19 public read paths, populated-response-contract-v2. Every counted response passed status, body, and relevant header checks. Ordinary cold source execution; no prepared path or source cache. Database provisioning precedes timing. Builds and benchmarks did not overlap.

| Metric | Before median | After median | Paired after/before | 95% interval |
|---|---:|---:|---:|---:|
| timeToReadyMs | 74.1012 | 73.8038 | 0.998677 | 0.979446–1.014308 |
| timeToAllPathsReadyMs | 81.5716 | 80.9608 | 0.995979 | 0.980635–1.009129 |
| throughputRequestsPerSecond | 10109.9 | 10624.2 | 1.049735 | 1.046245–1.055327 |
| latencyP95Ms | 3.14712 | 3.00065 | 0.954396 | 0.949465–0.957829 |
| cpuMsPerValidatedResponse | 0.128 | 0.123 | 0.960938 | 0.953125–0.960938 |
| rssBytes | 7.07297e+07 | 7.07297e+07 | 0.999884 | 0.998610–1.000811 |

Throughput improves 4.97%, p95 decreases 4.56%, and CPU per validated response decreases 3.91%. Startup and end-of-load RSS intervals include 1: no established improvement in either metric.

## Five compiled strategies against Node.js

Each strategy has ten alternating Node pairs. The following table reports paired VJ/Node medians. The evidence contains absolute values, ranges, confidence intervals, rejected-pair information, workload identity, and build identity.

| Strategy | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| native | 1.3674 | 1.3078 | 0.6694 | 1.7026 | 2.0135 | 1.1584 |
| typed-slot-interpreter | 1.1733 | 1.1187 | 0.7001 | 1.6649 | 1.6351 | 0.7285 |
| tiered | 1.3745 | 1.3210 | 0.6593 | 1.7349 | 3.0749 | 1.2974 |
| trace | 1.3910 | 1.3885 | 0.3816 | 2.9985 | 2.7230 | 0.9262 |
| whole-program-aot | 1.3802 | 1.3304 | 0.5998 | 1.8759 | 3.2953 | 1.3961 |

Typed-slot passes the six sampled metric gates. Native CPU is unstable around the 2x boundary; tiered and AOT CPU fail; trace throughput, p95, and CPU fail. These results do not establish full application acceptance.

## Correctness and evidence limits

The typed interpreter unit executable passed Debug and AddressSanitizer plus UndefinedBehaviorSanitizer runs. Storage tests cover zero-sized regions, 7/8/9-byte boundaries, region separation, zero initialization, stable addresses across relocation, and balanced allocations/releases. Existing closure, phi, GC-root, and suspended-task coverage remains in that executable. Product acceptance passed 44 IR, 32 lambda/lifecycle, 11 lambda-type, 65 semantic, 47 module, and 37 module-edge tests in Debug and ReleaseFast; 55 ordinary fixtures and 10 builtin ownership fixtures passed across the five strategies. This does not imply the broader W15 suite passes.

Before/after 120,000-response sampling runs are diagnostics, excluded from the 1.2 million uninstrumented comparison responses. Allocator leaf samples decrease, while typed execution remains the largest execution branch. Raw sample counts are not comparable CPU percentages or proof of a single complete root cause.

Warm artifact startup, full authenticated/mutation/media/HTML equivalence, peak RSS, long-running behavior, and graceful lifecycle parity remain unverified. The generic IR-to-checked-CFG pipeline remains present; this frame change does not resolve its startup cost.

## Reproduction

Retained stage: `zig-out/performance/cpp-contiguous-activation-2026-10-02`. Baseline: `zig-out/performance/cpp-product-builtin-owner-2026-10-02/typed-slot-interpreter`. Run stage helpers sequentially, with no concurrent build or benchmark:

```sh
python3 zig-out/performance/cpp-contiguous-activation-2026-10-02/run_acceptance.py
python3 zig-out/performance/cpp-contiguous-activation-2026-10-02/run_fixtures.py
python3 zig-out/performance/cpp-contiguous-activation-2026-10-02/run_builtin_fixtures.py
python3 zig-out/performance/cpp-contiguous-activation-2026-10-02/run_controlled_comparison.py
```

Durable raw records and helper copies: `docs/plan/evidence/cpp-contiguous-activation-*`. The stage manifest records source, helper, compiler, and launcher hashes. Sanitized executable identity and exit results are in the unit-results record.
