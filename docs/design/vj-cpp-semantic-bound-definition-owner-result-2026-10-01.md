# C++ semantic bound-definition ownership: measured result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope and root cause

The semantic consumers repeatedly resolved filesystem paths after import binding had already selected a defining module. Three instrumented compilation-attribution runs recorded 2,973 bound-owner calls costing 29.37–30.00 ms. These no-listen attribution runs are diagnostics, not startup benchmarks. Diagnostic instrumentation was removed before the performance comparison.

The C++ implementation now consumes the canonical bound definition identity through the compilation-owned module graph. It rejects conflicting identities, missing owners, and owners that have not completed semantic checking. Source implementation ownership takes precedence over interface ownership. Initial unresolved import binding retains responsibility for resolving an import. Complete transitive static checking, including uncalled bodies, remains enabled. No Rust code was changed.

This follows the separation between binding and identity consumption demonstrated by [Go objects and their package ownership](https://go.dev/src/go/types/object.go) and [Rust compiler definition identities](https://rustc-dev-guide.rust-lang.org/hir.html).

## Uninstrumented ordinary-product comparison

Ten alternating baseline/candidate pairs per concurrency used ordinary `vj run vjblog/api.vj`, disabled adjacent artifact/execution caches, and paired Node controls. Each observation validated 300 response statuses, bodies, and relevant headers. Both C++ builds use eager IR and the typed-slot interpreter; the historical driver labels `eager` and `reachable` mean baseline and candidate in this evidence, respectively.

| Concurrency | Baseline readiness median (ms) | Candidate readiness median (ms) | Paired candidate/baseline median | Bootstrap 95% interval | Candidate/Node median |
|---|---:|---:|---:|---|---:|
| 1 | 175.854 | 147.222 | 0.832 | 0.795–0.868 | 2.349 |
| 4 | 170.839 | 146.412 | 0.836 | 0.826–0.857 | 2.318 |
| 16 | 173.313 | 140.929 | 0.811 | 0.796–0.834 | 2.296 |

The result supports a startup improvement on the sampled workload. The 2x startup threshold remains unmet. The 300-response observations do not establish sustained-throughput acceptance. Full cross-runtime application parity and valid-artifact warm startup remain unverified. Other C++ strategies have not been remeasured for this semantic change.

## Correctness and evidence

- The symbol-table suite passed all 24 cases.
- The focused module-owner fixture passed identity mismatch, absent owner, incomplete owner, source-over-interface precedence, and readonly-view cases.
- The ordinary source benchmark completed all pairs with every measured response validated.
- C++ review reported no blocking ownership or lifecycle issue; its requested absent/incomplete-owner coverage was added and passed.
- `git diff --check` passed for the modified production and test files.

Evidence:

- [Controlled comparison](../plan/evidence/cpp-semantic-bound-owner-typed-ab-2026-10-01.json)
- [Compilation attribution](../plan/evidence/cpp-semantic-owner-attribution-2026-10-01.json)
- [Production change](../plan/evidence/cpp-semantic-bound-owner-change-2026-10-01.patch)

## Next investigation

Attribute the remaining startup time to owning operations after this change. Audit repeated semantic fact construction and eager IR materialization separately; retain complete checking and reject any design that merely shifts startup cost to the first request. Do not infer that all remaining IR is redundant from function counts alone.
