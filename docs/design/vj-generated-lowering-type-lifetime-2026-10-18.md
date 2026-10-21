# Generation-owned compiler-generated lowering types

Status: design before implementation, 2026-10-18 Asia/Singapore.

## Evidence and root cause

The full service gate stopped building the Blog migration program package with
`schemaBootstrap: owned SSA type anchor disagrees with admitted storage
(value=14, root=11, anchor=1, storage=0)`. The retained current producer is
cf61c1fa28d276b6cc64c105abdcee0ec9d12a2aae50bc81bbcd0b505a923fff.
Two initial builds passed; replaying the captured command/environment for 24
additional diagnostic rounds reproduced the exact error once. This is diagnostic
reproduction, not a reliability estimate or performance benchmark.
Evidence: docs/plan/evidence/owned-ssa-anchor-20261017T155931Z/.

`CheckedSourceProgram::lower_impl` adds stack-local generated Int/Bool types and,
when needed, a stack-local initializer signature/void result to type capture.
It persists their addresses in LoweringContext::type_identities. Deferred lowering
outlives lower_impl and dereferences those keys while deriving scalar roots.
Copying the identity map does not retain its pointees. Canonical graph admission
correctly rejects an Int identity selected for a Bool slot; it must stay strict.

## Comparison and decision

LLVM's context model gives Type entities a defined owning context rather than
function-stack lifetime. Official reference:
https://llvm.org/docs/ProgrammersManual.html#achieving-isolation-with-llvmcontext

Options: remove generated roots and depend on incidental source primitives;
reconstruct types during every deferred lower; retain the four generated types in
the existing immutable generation context. Select the last: source expressions
need not mention generated loop counters, and pointer-keyed maps need stable
pointees. This is one existing compiler owner, not a runtime or compatibility path.

## Boundaries and invariants

- Create LoweringContext before generated roots enter capture. Embed a noncopyable,
  nonmovable generated-type group in it; its initializer signature points to its
  own Void member. All four addresses remain stable for the context lifetime.
- The existing compilation graph retains source-derived semantic types. The
  generated group retains only compiler-produced types; neither borrows stack data.
- Publish a const shared context after maps are complete. Deferred lowering reads
  immutable types; no global singleton, mutable shared cache or new lock is added.
- Allocate before publication; allocation failure unwinds unpublished state using
  existing owners. No partial type map or artifact becomes visible.
- Canonical type ids, serialization, slots, admission checks, GC, cancellation,
  scheduling, fallback and tier boundaries are unchanged. Artifact generations
  still bind producer identity; incompatible older artifacts remain rejected.
- No fallback bypass on mismatched anchors. A failure stays an explicit diagnostic.

## Migration and acceptance

Replace all four stack Type objects with references to context-owned members and
remove the later duplicate context construction. Add a maintained C++ product test
that checks exact generated pointer membership/canonical storage, initializer
signature ownership, deferred loop execution after lower_impl has returned, and
context lifetime/release. Do not use undefined stack mutation as a test oracle.
Retain the observed failing build and previous binaries. Require current guarded
Fast/Safe suites, initializer/import/package/promotion checks, complete ordinary
source/program/AOT services, and separate diagnostic actual-tier observations.
Use repeated captured build commands only as supplementary evidence. No numeric
speedup or Node comparison is authorized by this correctness repair.

Backend/automation benefit: deterministic delayed compilation and package builds.
Agent benefit: explicit owner plus deterministic pointer/canonical checks rather
than probabilistic successful retries. Placement: compiler generation ownership;
complexity: four existing Type values move into an existing heap owner, no new
runtime subsystem. Performance improvement remains unknown.

## Qualification update (2026-10-18)

Implemented and verified in the declared scope. See
[the current audit](../plan/vj-final-goal-audit-2026-10-18-cold-aot.md)
for final producer identity, fresh Fast/Safe and service evidence, and remaining
goal-wide gaps. Earlier failures remain retained; no performance acceptance is claimed.
