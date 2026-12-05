# C++ startup cost selection

## Status

This is a source audit and an offline reanalysis of six earlier frozen-product
diagnostic runs. It introduces no production optimization and no new benchmark
score. The immutable aggregate candidate now has separately recorded five-strategy
qualification and [fresh application measurements](vj-cpp-immutable-aggregate-result-2026-10-02.md).
Its controlled startup intervals cross one, so no startup gain is established.
The earlier diagnostic timings must not be attributed to that changed source.

## Retire the old diagnosis

The ordinary C++ source command in `src/main.cpp` completes semantic checking,
calls `vj_cpp_product_run`, and returns before legacy generic IR construction.
The product runner uses `CheckedSourceProgram::lower_checked_graph`. The old
75 ms generic-IR region is absent from this path. Adding another execution
backend cannot remove a phase the current product no longer executes.

The [retained borrow-admission product](vj-cpp-borrow-admission-result-2026-10-02.md)
has readiness ratios of 0.7460–0.9625 relative to Node on the fixed short public
read contract. That is not the historical 3.28–3.60 ratio. It does not establish
warm-artifact, full-language, long-duration, write/error/lifecycle, or platform
acceptance. The current source has changed since that benchmark.

## Cost map and rejected priorities

The [frontend diagnostic](vj-cpp-current-frontend-and-runtime-cost-2026-10-02.md)
records complete semantics at 19.970–23.810 ms, checked CFG lowering at
5.928–7.777 ms, and typed setup at 3.652–4.097 ms. These are instrumented wall
intervals, not exclusive CPU or readiness measurements.

Reanalysis of module-total runs 4–6 gives:

| Region | Observed sum, ms | Interpretation |
| --- | ---: | --- |
| Dependency parsing | 4.223–4.836 | 51 distinct source paths; no repeated parse key |
| Edge resolution | 2.787–3.241 | Inside graph processing; not additive to graph time |
| Module setup | 0.395–0.557 | Already includes type contexts and builtin registration |
| Builtin registration | 0.290–0.397 | Repeated across modules, but a small measured interval |
| Declaration collection | 1.001–1.285 | Inside module semantic analysis |
| Type resolution | 1.905–2.598 | Inside module semantic analysis |
| Validation | 3.895–4.313 | Largest recorded dependency checking pass |
| Module publication | 0.076–0.104 | Does not explain the graph-admission interval |

Detailed runs 1–3 separately record 104 effect-propagation invocations per
process, totaling 0.379–0.390 ms, and 52 async checks totaling 0.139–0.146 ms.
Different logging groups are not an A/B experiment. Rounded per-module records
and instrumentation prohibit treating differences as removable cost.

These data reject builtin setup, effect propagation, publication, repeated
dependency parsing, and a backend-language switch as the demonstrated principal
startup optimization. They do not identify a single unnecessary operation
inside validation. Counting a repeated expression visit alone would not prove
redundancy: contextual typing, narrowing, initialization and effects can require
distinct facts.

The four inspected startup owners (`main.cpp`, `module.cpp`,
`semantic_analyzer.cpp`, and `type_checker.cpp`) still match the diagnostic
revision byte for byte. This supports source correspondence for those owners;
it does not make the whole changed product a measured revision.

## Mature mechanisms and applicability

- [Go compiler architecture](https://go.dev/src/cmd/compile/README): checked
  representations and indexed package exports separate responsibilities. Go
  still has several intermediate representations; their count alone does not
  establish inefficiency. Canonical checked facts are useful for VJ's remaining
  checker-to-CFG handoff. Reuse of validated artifacts must be a separately
  measured normal product path and cannot count as a cold-source improvement.
- [Rust compiler overview](https://rustc-dev-guide.rust-lang.org/overview.html):
  typed phases and query boundaries suggest explicit owners for established
  facts. Applying this requires contextual identity and dependency invalidation,
  not an AST-pointer result cache that skips flow-sensitive checks.
- [V8 lazy parsing](https://v8.dev/blog/preparser): defer expensive compilation
  of functions that need not execute immediately. This is not permission to
  defer VJ's required full static validation. Any deferred executable generation
  must consume already validated bodies and account for first-request cost.

These comparisons select investigation boundaries, not a predicted speedup.
No new cache, selector, fallback representation or lazy semantic rule is added.

## Next implementation gate

1. Attribute exclusive startup CPU and allocations inside graph admission and
   body validation, including type construction/comparison, contextual expression
   checks, binding/import publication and required flow analyses. Keep operation
   nesting explicit and aggregate diagnostics outside timed hot loops.
2. Select a replacement only when its measured cost can explain a material share
   of the remaining startup interval. For redundant semantic work, publish the
   authoritative checked fact at its owner and remove the downstream recovery
   traversal. For executable preparation, distinguish full checking from code
   generation and validate all five consumers.
3. Preserve rejection of invalid uncalled bodies before effects, canonical
   imported identities, recursive types, contextual conversions, captures,
   globals and suspension. A failure must not publish a partially checked graph.
4. Freeze the changed product and run alternating retained before/after ordinary
   source launches, plus equivalent first-response and request measurements.
   Publish absolute values, variation, paired intervals and regressions. Keep
   warm artifacts separate. Inconclusive results do not establish improvement.

The projected-place ownership work addresses a separate runtime/storage boundary.
It has no measured startup benefit and is not counted as resolving this gate.

## Evidence

[Cost-selection records and raw-log hashes](../plan/evidence/cpp-startup-cost-selection-2026-10-02.json) (unavailable)
contain the six per-run sums, record counts, limitations and source comparisons.
Original logs, qualification results and identities are retained in the
[frontend evidence manifest](../plan/evidence/cpp-current-frontend-cost-2026-10-02/SHA256SUMS.json) (unavailable).
No fresh application launch or performance run was performed for this reanalysis.
