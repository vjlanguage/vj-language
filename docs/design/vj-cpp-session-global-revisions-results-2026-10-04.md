# C++ session global revision component results

Status: focused component accepted. Persistent public REPL, selected debugging,
full product cutover and performance acceptance remain incomplete.

This records the first captured component generation. Its flat-prefix copy cost
has subsequently been replaced; see the
[radix catalogue results](vj-cpp-session-radix-catalogue-results-2026-10-04.md).
The original evidence and product identities remain unchanged.

## Implemented ownership boundary

The [persistent-session decision](vj-cpp-persistent-session-decision-2026-10-04.md)
selects a session catalogue with immutable submissions. Its first component adds
authenticated direct layout extension to `ProgramStateLayout` and state-preserving
publication to `ProgramInstance`. New globals are uninitialized until ordinary
execution stores their values. No source replay, initializer execution, legacy
fallback or user-visible effects occur during this operation.

Existing exact layout matching remains unchanged. Independent equal-type layouts,
sibling candidates, stale revisions and skipped revisions cannot authorize
publication. Private tokens retain only direct parent identity, avoiding recursive
ancestor teardown. Mutable slot storage grows geometrically.

## Final acquisition

Evidence: `docs/plan/evidence/cpp-session-global-revisions-final-2026-10-04/`.
Generated products are retained separately under
`zig-out/performance/cpp-session-global-revisions-final-2026-10-04/`.

The reviewed capture helper executes 17 commands: compiler identity, eight
separate translation-unit compilations, four links and four test executions.
Every command exits zero, its child is reaped and its process group exits.
Each translation unit has its own dependency file. Project inputs in their union
match identities recorded before compilation; project sources are archived and
products have fresh hashes. External compiler/SDK input hashes are observations,
not a standalone toolchain archive or platform qualification.

| Check | Ordinary | ASan + UBSan |
|---|---|---|
| Program instance and authenticated revisions | Pass | Pass |
| Injected allocation failure and retry | Pass | Pass |

Revision tests cover exact ownership, invalid/empty tails, direct publication,
unrelated/sibling/stale/skipped rejection, old values and managed/function roots,
new uninitialized reads, later stores and 20,000 successive extensions with only
the latest layout retained. The separate allocation fixture fails slot growth
and verifies unchanged layout, values and attached heap before a successful retry.
Assertions are explicitly enabled. Compiler and test stderr records are retained.

All 3,399 pinned Rust/Cargo inputs match the prior baseline. This is byte identity
for that recorded set, not discovery of newly added files. No Rust source or
standard-library implementation is modified by this component.

## Failed acquisition retained

The first acquisition under
`docs/plan/evidence/cpp-session-global-revisions-2026-10-04/` completed nine
compile/run commands but failed during archival. An absolute SDK dependency path
escaped the archival destination join and attempted a same-path write; filesystem
permissions rejected it. The failed acquisition is not accepted evidence.
The final helper copies only resolved project-contained paths; external files are
read for identity only. Review also required separate dependency files and
immediate process ownership receipts before the fresh acquisition.

## Limits and next owner

The public CLI is not wired to this component. All-five-strategy integration is
not established by compiling this shared component. No startup, throughput, p95,
CPU or memory benchmark is measured here, and prior scores are not attributed to
these changed sources.

Immutable type-table extension currently copies its prefix, producing quadratic
cumulative work for repeated small additions. This remains a known design cost;
the stable catalogue owner must establish an appropriate persistent identity
representation before real long-lived interactive admission. Old backend revision
compatibility, incremental checking/lowering, scheduler submission admission and
retained services also remain open. These are prerequisites to public REPL and
debug qualification, not completed behavior.
