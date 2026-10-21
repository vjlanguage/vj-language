# VJ final-goal audit: declaration-owned initializer construction

Observation: 2026-10-18 Asia/Singapore. RED. Goal active, full original acceptance
0/8, two known major blockers open. Producer `f7f94938a8c94e9b626e2eedc0141b3a19888e3568cb3c7a6bd372c366238329`.
Cohort `docs/plan/evidence/initializer-construction-20261017T214848Z` retains 3865 observed input identities and
1943 selected payload hashes. Provenance counts are not completion.

## Implemented and verified boundary

CheckedExecutionInstances now owns a heap-stable construction record for each exact
canonical global declaration, with its own discovery and checked type/callable view.
Ordinary lambda provenance, type-root capture and initializer CFG lowering consume
that record directly. The pooled globals view/discovery and reverse lambda owner
map are removed. The shared instance interner and runtime global allocation model
are unchanged. Graph order remains initialization order. This is compiler resource
ownership, not independent package construction or a new runtime selector.

Fast/Safe six-group qualification passes. The new direct case verifies five distinct
views, two generic global closures, exact origins, duplicate canonical rejection,
ordered and once-only initialization with result42, compiler generation pinning,
source-free program replay and native-image AOT transport/results. It does not prove
native instruction execution. Sampled geometric allocation failures recover; null
OOM results require confirmed injection and the exact established diagnostic.
Views clear before their owned type arenas. Scoped review has no remaining
 actionable findings. No clang-tidy/cppcheck run claimed.

Current package54 (six expected rejections), dependency29, imports78, initializer30,
authority10 and owner checks pass. Ordinary and separate diagnostic service lanes
each validate240 responses. Computation9 cases/42 responses and six actual promotion
cases pass. Two source mutations invalidate old packages; explicit artifacts remain
immutable. Reporter/provider oracle checks pass. Runtime receipt does not establish
formal release or source provenance acceptance.

The original shared-source diamond still passes19 supporting commands then rejects
with duplicated dependency export identity before effects. Shared program/AOT and
mutation cases did not execute. Five common declaration IDs agree across providers,
but package IDs still differ and both providers retain mixed source units. B2 stays
open. B1 original missing reset acknowledgement stays open despite passing controls.

## Full original requirements

| Condition | Current evidence and remaining gap |
|---|---|
| 1. Legacy ordinary ownership retired | Unproven; source tables still mix local package resources |
| 2. Express/Blog unified model | Scoped integration passes; complete effect/equivalence coverage incomplete |
| 3. Five coordinated tiers | Six actual promotion cases pass; full transition/fallback/failure matrix incomplete |
| 4. Packages/artifacts/invalidation | Initializer ownership qualified; original shared-source construction still fails |
| 5. Lifecycle/cancellation/GC/host/shutdown | Scoped gates pass; original reset attribution and full matrix incomplete |
| 6. Source-cold/artifact startup | Independent equivalent performance unknown |
| 7. Throughput/p95/CPU/memory | Each independently unknown |
| 8. Current equivalent evidence for all requirements | Coverage remains incomplete |

No original condition or major blocker closed. All six performance categories,
Node ratios, expected improvement, remaining duration and overall completion remain
unknown. No new Node comparison ran. Next root is complete package-owned construction
with importer-independent package and concrete-instance identities, shared state and
once-only initialization, qualified by the original source/program/AOT/invalidation
gate. Environment-file work remains independent.
