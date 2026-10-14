# C++ Bound Definition Owner: Implementation and Startup Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope and implementation

The C++ semantic binder now publishes a borrowed defining-module identity on
imported symbols. Symbol construction initializes it, worker cloning retains
it, and builtin rebinding clears it. Enum members and imported struct methods
retain the same owner. A re-export publishes an owner pointer only when its
canonical path agrees with the export's defining origin.

IR imported-function lookup now consumes a bound identity through
`module_loader_get_definition_owner`. This operation performs exact identity
lookup in the checked graph; it does not resolve a filesystem path or load a
module. A published source implementation takes precedence over a declaration
interface with the same identity. Synthetic references may carry the canonical
origin path already established by the graph; this is an exact identity lookup,
not a path-resolution fallback. Missing ownership produces an explicit compiler
error. Module objects remain owned by the compilation session, not by symbols.

This replaces the measured repeated imported-function owner operation. It does
not yet replace generic IR, the semantic checker, or every module lookup API.
The [canonical checked-program proposal](vj-cpp-canonical-checked-program-pipeline-2026-10-01.md)
remains a larger migration with its own correctness gates.

## Verification

- `zig build test-symbol-table test-definition-owner -Dcpp-solution=cpp-typed-slot-interpreter -Doptimize=ReleaseFast` passed: 24 symbol tests and the focused graph-owner fixture.
- The owner fixture covers a graph identity whose file is absent, rejection of a relative import specifier, source implementation precedence, read-only graph reuse, and missing identity.
- C++ review found a mismatching re-export owner hazard and an omitted struct-method owner; both were corrected. No additional demonstrated ownership or concurrency defect remained. clang-tidy and cppcheck were unavailable.
- Five scalar scenarios (transitive import, alias shadowing, callback return, re-export, and diamond graph) passed both baseline and candidate, with actual result payloads checked. See [scalar evidence](../plan/evidence/cpp-bound-definition-owner-scalar-correctness-2026-10-01.json).
- Six older assertion-based fixtures were rejected by both versions with the same preexisting missing/unbound-function-target backend error. Their [failure record](../plan/evidence/cpp-bound-definition-owner-import-correctness-2026-10-01.json) is a coverage limitation, not a passing test.
- The paired ordinary source VJBlog runs validated every measured response status, body, and relevant header.

This is focused correctness evidence, not a claim of complete language or
cross-platform acceptance.

## Typed-slot interpreter A/B

Both builds use ReleaseFast and `-Dcpp-solution=cpp-typed-slot-interpreter`, with
the same default eager IR policy. They differ by the
[recorded implementation patch](../plan/evidence/cpp-bound-definition-owner-change-2026-10-01.patch).
The comparison driver interleaved baseline and candidate for ten pairs, with
independent equivalent Node controls and concurrency 1, 4, and 16. Each
observation validates 300 responses. Adjacent artifacts and the execution cache
are disabled to measure cold-source compilation through ordinary `vj run`.

| Concurrency | Baseline ready, median ms | Candidate ready, median ms | Median paired candidate/baseline | Bootstrap 95% interval | Candidate/Node ready, median paired ratio |
| --- | ---: | ---: | ---: | --- | ---: |
| 1 | 201.042 | 174.140 | 0.8697 | 0.8579–0.8760 | 2.8583 |
| 4 | 197.375 | 173.639 | 0.8788 | 0.8555–0.8838 | 2.8367 |
| 16 | 199.936 | 173.571 | 0.8706 | 0.8533–0.8824 | 2.8503 |

All-path readiness improves similarly. Startup is approximately 12–13% faster
in this controlled workload, but still exceeds the 2x initial target. Short-run
throughput candidate/baseline confidence intervals include 1 at all three
concurrencies; no sustained-throughput improvement is established.

Raw results, absolute values, ranges, binary identities, workload, and controls
are in the [A/B evidence](../plan/evidence/cpp-bound-definition-owner-typed-ab-2026-10-01.json).
The driver uses historical `eager` and `reachable` labels: here they mean baseline
and bound-owner candidate, respectively. Both builds use eager IR; no
reachability optimization is measured. Evidence includes an explicit label map.

Reproduction from the recorded baseline and candidate artifact directories:

```sh
python3 scripts/benchmarks/compare_cpp_ir_startup.py \
  zig-out/performance/bound-owner-2026-10-01/baseline \
  zig-out/performance/bound-owner-2026-10-01/candidate \
  docs/plan/evidence/cpp-bound-definition-owner-typed-ab-2026-10-01.json \
  --pairs 10
```

## Remaining acceptance

All five C++ strategies built successfully and completed the current cold-source
comparison below. Warm artifact startup, longer endurance runs, and complete
application differential parity remain unverified. The full goal remains unmet.

## Current five-strategy comparison

All five build flags completed ReleaseFast builds using this C++ frontend change.
Each strategy then ran ten alternating VJ/Node pairs at concurrency 16, with
10,000 requests per observation. Every measured status, body, and relevant
header passed the harness's sampled-route equivalence check; ten pairs were
qualified for each strategy. No startup tracing was enabled for these runs.

**Equivalence boundary:** the harness explicitly records complete application
cross-runtime differential parity as incomplete. These results cover its fixed
sampled request workload and remain diagnostic for the full language goal.
They do not establish equivalence of every application route, error case, or
lifecycle. No overall acceptance claim follows from this table.

Values below are medians; the parenthesized ratios are median paired VJ/Node
ratios, not ratios computed from separately aggregated medians. RSS is measured
at the end of the request workload.

| C++ flag | Ready ms (ratio) | Requests/s (ratio) | p95 ms (ratio) | CPU ms/valid response (ratio) | End RSS MiB (ratio) |
| --- | ---: | ---: | ---: | ---: | ---: |
| `cpp-native-baseline` | 189.351 (3.140x) | 9540.9 (0.546x) | 2.704 (1.707x) | 0.232 (3.511x) | 136.29 (1.456x) |
| `cpp-typed-slot-interpreter` | 180.391 (2.986x) | 10740.5 (0.613x) | 2.280 (1.438x) | 0.123 (1.878x) | 85.22 (0.908x) |
| `cpp-tiered-jit` | 191.485 (3.120x) | 9556.1 (0.546x) | 2.689 (1.698x) | 0.235 (3.583x) | 143.77 (1.532x) |
| `cpp-trace-jit` | 192.138 (3.148x) | 5827.7 (0.332x) | 4.198 (2.664x) | 0.204 (3.091x) | 101.88 (1.086x) |
| `cpp-whole-program-aot` | 193.263 (3.074x) | 9290.3 (0.533x) | 2.854 (1.810x) | 0.245 (3.712x) | 140.23 (1.494x) |

Typed-slot is the best current strategy on this sample: its startup remains
above 2x, while its measured runtime ratios are numerically within the initial
thresholds. The three LLVM compilation strategies exceed 3.5x Node CPU per
valid response here; trace additionally falls below half Node throughput and
exceeds twice Node p95. These are observed costs, not an attribution to a
particular runtime component. A request CPU profile is required before selecting
a runtime redesign.

Each raw result contains Node absolute values, ranges, bootstrap intervals,
workload, provisioning, build flag, and response-validation evidence:

- [cpp-native-baseline](../plan/evidence/cpp-bound-owner-five-native-c16-10000-2026-10-01.json)
- [cpp-typed-slot-interpreter](../plan/evidence/cpp-bound-owner-five-typed-c16-10000-2026-10-01.json)
- [cpp-tiered-jit](../plan/evidence/cpp-bound-owner-five-tiered-c16-10000-2026-10-01.json)
- [cpp-trace-jit](../plan/evidence/cpp-bound-owner-five-trace-c16-10000-2026-10-01.json)
- [cpp-whole-program-aot](../plan/evidence/cpp-bound-owner-five-aot-c16-10000-2026-10-01.json)

[Build and source identities](../plan/evidence/cpp-bound-owner-five-build-identities-2026-10-01.json)
record binary digests, flags, environment, Git revision, and source-input digests
for the dirty worktree. The controlled A/B above proves an improvement only for
typed-slot; this five-way current-state comparison does not independently prove
the same percentage improvement for each other backend.

Reproduce each current-state observation with its corresponding artifact root:

```sh
VJ_ARTIFACT_ROOT=<artifact-root-for-selected-cpp-solution> \
BENCHMARK_VJBLOG_LANE=source BENCHMARK_COMPARE_NODE=1 \
BENCHMARK_ROUNDS=10 BENCHMARK_CONCURRENCY=16 BENCHMARK_REQUESTS=10000 \
BENCHMARK_OUTPUT=<result.json> \
node scripts/benchmarks/run_vjblog_api_baseline.mjs
```

## Remaining startup cost after ownership replacement

A separate single diagnostic run, with startup tracing enabled, attributes
58.756 ms to source-interface preparation inside 61.201 ms of the enclosing
semantic phase, 49.770 ms to generic IR generation, 6.622 ms to checked-CFG
lowering, and 9.319 ms to typed-program setup. The semantic and interface times
overlap and must not be added. This diagnostic does not establish further
performance gains or an uninstrumented phase comparison.

The next startup investigation must divide the remaining source-graph semantic
work and generic-IR construction by owning operation, then migrate the largest
confirmed duplicate semantic decisions into the canonical checked program.
The [current phase trace](../plan/evidence/cpp-bound-owner-current-startup-phase-2026-10-01.json)
is separate from the ten-pair benchmarks. Complete static checking remains
mandatory. No Rust code was changed and no Rust fallback was enabled.
