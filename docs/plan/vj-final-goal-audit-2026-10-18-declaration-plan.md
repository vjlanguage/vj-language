# VJ final-goal audit: sealed declaration construction authority

Observation: 2026-10-18 Asia/Singapore. **RED**. Goal active; full original
acceptance 0/8, two known major blockers open. Producer `e71af7cea67744cfd97e694b4a78c9a24d1ff0c2a3623c62d55e7d054074da9f`.
Cohort `docs/plan/evidence/declaration-construction-plan-20261017T213411Z` retains 3864 observed input identities and
1948 selected payload hashes. Counts establish provenance, not completion.

## Implemented boundary

PackageTypedProduct now seals exact local declaration/module/package membership,
enclosing method ownership, canonical package declaration inventories and global
initializer inventories before executable lowering. Initializer inventory does
not authorize execution order; the checked graph still owns dependency order.
Declaration keys bind canonical module path, own source SHA256, kind and offset;
incoming importers, AST addresses and executable instance traversal are excluded.
Missing or inconsistent retained local source snapshots reject before identity
publication. Catalog/index/package vectors publish transactionally after allocation.
Sealed lookup is immutable; borrowed semantic pointers remain compiler-lifetime
references and do not enter runtime tables or artifacts.

Ordinary source binding consumes this authority. The duplicate post-lowering AST
ownership walk is removed. GlobalID derives from the declaration digest through a
separate domain. Function instance IDs still use traversal counters, package IDs
still include importing closure input and source lowering still mixes local package
data. A declaration inventory is not an independent executable package plan. No
compatibility selector, duplicate evaluator or alternative runtime is introduced.

## Current qualification

Fast/Safe six-group core qualification passes. Direct tests cover pre-seal lookup
denial, exact package/method/template/global membership, foreign lookup rejection,
input/entry order stability, reset/reseal, three source-snapshot failures, fresh
AST pointer independence and own-source mutation invalidation at unchanged offsets.
Sampled geometric allocation budgets prove rollback and retry; they do not cover
every allocation position. Review found no remaining actionable scoped issue after
the source-snapshot guard. No clang-tidy/cppcheck run claimed.

Current ordinary package54, dependency29, imports78, initializer30, authority10 and
owner workflows pass. Ordinary and independent diagnostic services each validate240
responses; computation9 cases/42 responses and six actual promotion cases pass.
Adjacent source invalidation and explicit artifact immutability pass. Reporter and
provider oracle checks pass. Runtime receipt does not accept formal release/source
provenance. Failed intermediate invocations and their dispositions remain retained.

The mandatory independent two-provider source diamond passes19 supporting commands
then rejects duplicated dependency export identity before initialization/output.
Later shared program/AOT/mutation cases did not run. Fresh ordinary provider traces
prove all five common source declaration digests agree across both providers, while its
package IDs still differ and both retain mixed units. This verifies the new catalog
property, not shared package construction or B2 closure. B1 original missing reset
acknowledgement remains unresolved despite passing registered cancellation checks.
Nested/cyclic package construction, portable template/instance ownership and nested
collapsed-import placement remain unaccepted.

## Original goal audit

| Condition | Evidence and remaining gap |
|---|---|
| 1. Legacy ordinary ownership retired | Unproven; mixed source owner and bootstrap consumers remain |
| 2. Express/Blog unified contract | Scoped integration; full semantic/effect equivalence unproven |
| 3. Five coordinated tiers | Actual promotion controls pass; full transition/failure/fallback matrix incomplete |
| 4. Packages/artifacts/invalidation | Declaration authority verified; original shared-source construction failed |
| 5. Lifecycle/cancellation/GC/host/shutdown | Scoped controls pass; B1 attribution and full matrix incomplete |
| 6. Source-cold and artifact startup | Unknown equivalent performance acceptance |
| 7. Throughput/p95/CPU/memory | Independently unknown |
| 8. Current equivalent evidence for every requirement | Requirement-wide coverage incomplete |

No original condition or major blocker closed. Six performance categories, Node
ratios, expected improvement, remaining effort and duration remain unknown. No new
Node comparison ran. Next work is complete package-owned executable construction,
importer-independent package and concrete-instance authority and once-only shared
initialization under the original source/program/AOT/invalidation gate.
Environment-file work remains independent of the critical path.
