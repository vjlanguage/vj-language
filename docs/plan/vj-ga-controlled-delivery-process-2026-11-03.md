# VJ GA: Controlled Development, Verification, and Release

Effective snapshot: 2026-11-03. This process controls a real release candidate
and the separately requested seven follow-up optimizations. It does not turn
historical results, emulated timing, or a checklist count into release proof.

## Frozen baseline and release scope

1. Fix the release version, supported target triples, public language and
   library surface, representative workloads, and quantitative performance
   thresholds before the final acquisition. Record the rationale and source of
   each threshold; an unspecified threshold is **unknown**, not a pass.
2. Identify the frozen source tree and its manifest, build configuration and
   toolchain for each target, binary SHA-256, standard-library package hash,
   workload/fixture revisions, verifier revision, and immutable evidence root.
   Record the complete target and ABI; do not mix native and emulated results.
3. The [26-gate inventory](vj-ga-release-readiness-inventory-2026-11-03.md) is
   the provisional minimum. Reconcile it against the fixed support scope and
   actual verifier predicates, then version and freeze the resulting inventory.
   Preserve the old inventory and explain each added, removed or split gate.
   Do not silently change the denominator to improve a percentage.
4. A source, binary, package, toolchain, target, workload, verifier or threshold
   change invalidates affected evidence. Record dependency impacts and rerun
   affected gates for the new identity. Different binaries cannot inherit an
   acceptance result merely because a local fixture passed.

## State transitions and measurable exit conditions

| State | Required evidence | Exit condition |
|---|---|---|
| Baseline | Source, binary, targets and workloads identified; before measurements or explicit unknowns | Identity record complete; each known blocker reproduced or recorded as not yet reproduced |
| Diagnose | Profile or failure evidence with exact input and owner | Root cause supported by direct evidence; alternatives and uncertainty recorded |
| Implement | Small owning-boundary change; safety invariants and failure paths stated | Review complete; no compatibility selector, duplicate runtime or weakened check |
| Component verification | Targeted tests including failure, fallback and regressions | All applicable tests pass on the exact source; failed attempts retained |
| Product correctness | Same-producer VJ prerequisite followed by full cross-runtime correctness | Both gate checkers pass with byte-authenticated evidence on every applicable target; no partial fixture substituted |
| Performance acceptance | Equivalent native workloads, only after correctness | Multi-round means, p50/p95/p99, standard deviation and 95% CI pass predeclared thresholds; startup phases separate; no Node claim if correctness fails |
| Release candidate | Frozen binary and package, metadata, documentation and provenance | 100% of applicable frozen GA gates passed, 0 failed, 0 unknown, 0 unresolved GA blockers; independent replay passes |
| Released | Committed source/version, exact tag, branch and tag pushed | Remote commit/tag and downloaded release assets verified against recorded hashes; publication action follows the authorized release scope |

Use `scripts/checks/product/check_vj_complete_correctness_gate.py` to authenticate
the VJ-only prerequisite and
`scripts/checks/product/check_vj_full_replacement_correctness_gate.py` for the
paired correctness gate, using the matching evidence manifest, binary and
target. These checks are necessary within their scope, not proof of every
language, platform or release condition. The original GA1 producer remains
`837224c9bb40e267913558f6919c95056f72d620306c0a5c52a22e3ea2cee272`;
the diagnostic candidate is a different binary. Never relabel a candidate
result as GA1 evidence.

## Daily control metrics

Record each update as a timestamped immutable snapshot, including:

- `gate_passed / gate_total`, `failed`, `unknown`, and the denominator version;
- `GA_blockers_open`, their owner, exact reproduction, next action and last
  result; distinguish observed failures from absent evidence;
- target and producer identity, source/package/workload revisions, and the
  number of exact-producer lane/workload cases passed and required;
- follow-up optimization checkpoints separately: 8/35 scoped checkpoints and
  0/7 full contracts at the initial snapshot;
- new accepted gates and regressions since the previous snapshot, links to raw
  outputs, and next objectively measurable checkpoint;
- measured elapsed times per verification stage and actual throughput over
  dated snapshots. Forecasts require observed work rates and explicit remaining
  work; no fabricated release date or person-day estimate.

A gate is `passed` only after an authenticated applicable verifier meets its
complete predicate. `failed` requires a concrete observed failure; a missing
report is `unknown`. A partial pass is a scoped observation, not an entire
gate. The provisional 26-gate GA1 snapshot was **1 passed, 3 failed, 22
unknown**. The rc.1 snapshot (same gates, new subject) is **8 passed, 0 failed,
18 unknown**. Neither may be presented as a work-effort percentage or as the
readiness of a different producer.

## Immediate critical path

1. Done 2026-11-03: frozen `v1.0.0-rc.1` at `5413d15e` on `release/v1.0.0-rc`
   with recorded producer identity
   ([identity](evidence/rc-freeze-20261103-local/identity.json) (unavailable)). Still open:
   release archive, tag, formal acceptance and an independent reproducible
   rebuild (R01-R04).
2. Done 2026-11-03: the complete VJ-only gate passed on the rc.1 producer for
   native ARM64 macOS, including provider invalidation (C08) and warmed
   request-bound JIT in the source and program lanes
   ([gate](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable)).
   The cancellation matrix by itself still shows no request-bound JIT lane.
3. Fix the supported target matrix (R05) and the GC stress, checked fallback
   and deoptimization evidence for C09.
4. Run the paired HTTP, Blog, worker, drain, computation and concurrency gate
   on the same rc.1 producer. If a gate fails, fix its owner and repeat all
   evidence invalidated by the change.
5. Establish predeclared native-target performance acceptance, run equivalent
   repeated tests and then verify packaged release metadata and distribution.

This is a priority sequence, not a claim that the seven requested optimizations
are complete. Their explicit invariants, measurements and evidence requirements
remain in [the follow-up control plan](vj-ga-followup-progress-control-2026-11-03.md).
