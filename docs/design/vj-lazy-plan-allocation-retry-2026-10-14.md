# Transactional lazy function-plan recovery

Status: Implemented and scoped verified. Full replacement correctness remains incomplete.

## Evidence and placement

The tier-preparation review confirmed that `ensure_function_plan` caches a caught
allocation exception as a permanent semantic error. Retrying baseline/AOT on the
same checked generation cannot recover. Inspection also found that
`ensure_shared_locals` sets its attempted bit before allocating its bitmap, which
can make a subsequent frame omit real shared cells after allocation failure.

This runtime-core correction supports long-lived backend and automation services.
An explicit publication boundary improves agent verification and repair. No new
language API, selector, package adapter or alternate execution loop is required.

## Design and boundaries

The function-plan builder owns its frame, blocks, target, operations and native
metadata in local RAII values. Its only FunctionPlan publication is the final
non-throwing shared-pointer move into the descriptor. Valid independently
published prerequisites may remain after a failed outer build. Rebuilding this
pure metadata introduces no user effects or duplicate execution. Deferred body
publication has its own transaction and is not changed by this decision.

Build shared-local metadata in a local bitmap and local structural-error string
under its existing mutex. Move both into the cache and set attempted only after
all construction succeeds. Copying the completed bitmap to a caller can throw;
the immutable completed cache remains valid. All concurrent readers are serialized
by that cache mutex. The FunctionPlan gate admits one builder; waiters retry after
an OOM producer clears building and signals them. No permanent plan error is
written for OOM. The original bad_alloc still reaches its scheduler or optional
tier owner for typed settlement. Avoid allocating diagnostic strings during this
exception cleanup. Structural rejection remains cached and terminal.

This applies the fallible-construction boundary described in the
[LLVM Programmer's Manual](https://www.llvm.org/docs/ProgrammersManual.html#fallible-constructors)
to VJ's existing publisher rather than importing LLVM's API. A new generic state
machine would add ownership and transition complexity without improving these
mutex-protected publishers. Simply clearing the outer error was rejected because
it would preserve the incomplete shared-local cache.

GC authority, checked types, generation identity, host effects and native cursor
fallback remain shared across tiers. There is no change to runtime root lifetimes,
scheduler settlement or retirement. Fault retry does not imply retrying a failed
user task; a later task or tier preparation may reuse the same immutable program.

## Verification and migration

Before the implementation, inject allocation failures into an unbuilt function
plan. Sweep allocations until complete construction succeeds, proving every
observed failing point leaves no executable plan and supports concurrent retry
to one shared plan. Separately fail shared-cell bitmap construction and verify
that recovery retains the real shared-cell mark. Exercise authenticated AOT
preparation with lazy plans present, then verify Fast/Safe product, scheduler and
GC checks and the ordinary product workload. Archive source/binary/package
identities, failure output and current multi-round VJ acquisitions independently
of build caches. No new Node comparisons before full replacement correctness.

Background compilation admission/futures and deferred body OOM recovery remain
separate acceptance scopes. Healthy workload timing does not quantify the benefit
of fault recovery. Full performance and replacement correctness remain incomplete.

## Acquired checks

Evidence: `docs/plan/evidence/lazy-plan-retry-20261014T153800Z/`. Pre-change
Fast failed concurrent plan retry after allocation failure. Final Fast/Safe
sweeps recover 26 plan, 185 AOT and four shared-cell bitmap failing allocation
points. Original catalog identity is retained; concurrent readers observe one
plan. Safe scheduler/GC, guarded product build, final-binary owner/compiler-owner/
middleware and full Blog GA pass. Scoped C++ review has no unresolved findings;
clang-tidy and cppcheck are unavailable. Fresh ordinary Blog, long GC-policy and
separate source/artifact acquisitions pass. These remain VJ-only diagnostic
evidence. GA rebuilt the product; before/after binary identities are retained
and every linked acquisition authenticates the final GA-produced identity.
