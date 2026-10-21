# VJ final-goal audit: canonical source-unit capture

Observation: 2026-10-18 Asia/Singapore. RED. Full goal remains active/unproven.
Zero new complete final-condition acceptances; two known blockers remain open.

## Identity and scope

Producer SHA-256: `e6e8491d30646ceae4525f254a827a841b2eb49ba5746d00142e471e2fc9b532`. Cohort: `docs/plan/evidence/unit-capture-20261017T194213Z`.
Final Fast/Safe core commands match all nine recorded edited/related source inputs.
The checkpoint binds 3852 input identities. The payload manifest retains
1704 selected acquisition hashes, including failed attempts and raw
command outputs. These are provenance populations, not completion percentages.

## Confirmed root cause and implemented decision

Copying already published source pools encodes demand order into unit generation.
The new regression reproduced this defect: opposite publication orders failed
whole-generation equality. Compiler lowering now records original resource-prefix
counts and the deferred-function mask before exposure. Baseline publication keeps
this immutable metadata. Capture rebuilds every originally deferred body from its
one cached private lowering result in local function order. It retains eager
initializer resources and all globals, literals, captures, local types and host
anchors. Capture releases table publication locks before reading private futures.
No AST traversal or alternate lowering path is introduced.

Linked registry results are placement independent. Existing shared publication
performs placement; the retired placement-specific lowering overload is removed.
Fallback embedding identity hashes reconstructed canonical tables. Retained unit
catalogs obey the caller's current nested/wire limits. Optimized source owners
without retained canonical units reject capture rather than relabel optimized
instruction positions as original bodies.

Ordinary `vj build` now captures complete units, links/admit them and freezes a new
canonical baseline before artifact writing. Optional AOT optimizes that canonical
owner and emits native code from the final component. Original owners remain alive
until replacement admission succeeds. The v16 envelope still serializes a flat
image and does not restore a reusable unit catalog; this is a pending migration
step, not a compatibility solution or complete provider replacement.

## Verification

- Fast/Safe prelude, product, database, GC, scheduler and cost-profile suites pass.
- Opposite-order capture has identical IDs, table wire and logical references.
- Captured units execute after compiler/source construction owners die; global
  state, closures and strings produce the required response.
- Narrowed retained-catalog limits reject. Nested capture selects three source
  owners, preserves a leaf at different placements, reuses private jobs with zero
  duplicate callbacks, roundtrips full units, and executes without compiler state.
- Existing nested controls retain 802 recovered allocation failures and eight
  publication races. These finite controls are not exhaustive concurrency proof.
- Dependency29, import78, initializer30, authority10 and owner checks pass.
- Ordinary services240 and separate diagnostic services240 validated responses pass.
- Computation cancellation/shutdown nine cases/42 responses and six actual target
  native/JIT/trace promotion cases pass.
- Full package CLI accepts 51 cases: **46 successful commands and five validated
  expected rejections**. The next `interface-source` command fails on overlapping
  flat providers. Later full-package staleness checks remain unexecuted.

The earlier display saying 51 successful commands plus five rejections was a
counting error; current views now use the exact partition above. Raw historical
acquisitions are unchanged. No new Node comparison ran. All six performance values,
Node ratios, expected performance improvement, remaining effort and duration are
unknown. Scoped C++ review found no actionable issue; no static-analysis run is
claimed.

## Original eight final conditions

| Condition | Current state | Remaining acceptance |
|---|---|---|
| 1. Retire legacy ordinary ownership | Unproven | Exhaustive current/transitive owner inventory and replacement qualification |
| 2. Express/Blog unified runtime/package | Scoped integration only | Full input/error/effect equivalence |
| 3. Five coordinated tiers | Unproven | Complete transitions, failure, fallback and representative coverage |
| 4. Packages/artifacts/invalidation | Failed | Shared transitive storage/data ownership and complete package/invalidation matrix |
| 5. Lifecycle/cancellation/GC/shutdown | Unresolved historical failure | Original reset acknowledgement attribution and full lifecycle matrix |
| 6. Source-cold/artifact startup | Unproven | Independent equivalent current repeated measurements after correctness |
| 7. Throughput/p95/CPU/memory | Unproven | Each independent original threshold |
| 8. Current equivalent reproducible evidence | Unproven | Requirement-wide provenance and equivalence beyond finite scoped cases |

## Next required exit

Replace v16 flat-only proof with bounded authenticated complete-unit persistence
and restoration. Graph providers must compose equal complete units exactly once,
preserving every data owner and initializer, and reject conflicts/partial overlaps.
Validate source/program/AOT, stale generations, all invalidation paths and final
metadata equivalence. Do not choose a larger flat image or deduplicate functions.
B2 remains open until this full gate passes. B1 remains the original unresolved
reset-acknowledgement attribution; passing retries cannot close it.
