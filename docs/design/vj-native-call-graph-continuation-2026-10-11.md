# Native Call-Graph Continuation

Status: design decision for the next execution-boundary implementation.

## Finding

The current native baseline lowers ordinary `CALL_DIRECT` to a scheduler
boundary. The scheduler then allocates a child frame, transfers arguments,
records a parent edge, executes the child, validates its result, retires the
child, and resumes the caller. This sequence is correct but is paid for every
synchronous call. The current telemetry profile shows that this boundary is
the dominant repeated execution cost on both source and checked-artifact
paths.

The first leaf rewrite removes only authenticated one-block wrappers. The
remaining hot functions contain control flow and therefore still cross the
managed-call boundary. The next unit of optimization must be a checked
call-graph continuation, not another selector or benchmark-specific shortcut.

## Decision

Add a package-owned `DirectCallPlan` for an authenticated synchronous callsite.
The plan describes a bounded native continuation that executes a callee region
in the caller's value storage and returns to the caller continuation without
entering the scheduler. The plan is admitted before frame layout and native
code emission, and is immutable with the checked package.

The first region admitted by this plan has these limits:

- the target is synchronous, non-recursive, and has no `Task` result;
- the region is finite and acyclic; loops, back edges, suspension, and
  indirect calls remain explicit managed boundaries;
- nested direct calls are permitted only when their entire reachable
  synchronous descendant graph is authenticated, finite, and within the same
  package-derived growth bound; otherwise the enclosing call remains a managed
  boundary;
- parameters and immutable value operands are remapped into the caller's
  canonical value space;
- no shared-local store, closure capture, global mutation, or allocation may
  occur in the region;
- host operations are admitted only when their checked operation plan is
  nonallocating and non-suspending;
- every return path has one authenticated result carrier and a checked
  continuation edge;
- code growth and region depth are bounded by package-derived limits.

The original callable declaration and direct-call identity remain intact for
first-class calls and for any callsite that does not satisfy the plan.

Private, non-shared locals are remapped to fresh caller-local slots during
region cloning. Locals participating in closure shared-cell capture remain
outside the plan because their ownership belongs to the environment store.
The checked CFG also has a structural single-return normalization helper, but
it is not enabled in the product path until cloned failure and return values
have a complete type-preserving mapping proof.

## Runtime contract

The continuation runs under the caller's existing native borrow and root
lease. It may read and publish only values in the caller's admitted frame. It
cannot retain a `ComponentValueAccess`, invoke the scheduler, collect, or
cross an async/effect boundary.

If any operation reports allocation, suspension, unsupported host behavior,
invalidated tier state, cancellation, or failure, the continuation exits at
the exact authenticated instruction. The caller cursor and root state are
published before returning to the scheduler, which resumes through the normal
typed boundary path. No partial result is visible on a failed exit.

This makes the fast path equivalent to an inlined synchronous call while
keeping the existing scheduler as the semantic fallback and deoptimization
owner.

## Ownership and invalidation

- The checked package owns the immutable plan and all value/root metadata.
- Native code receives only package-authenticated plan indices.
- A plan is invalid when its package generation, frame layout, operation
  table, host capability generation, or tier generation differs from the
  native code that requested it.
- Cancellation and shutdown revoke new continuation entries and wait for the
  current native borrow to return before releasing package or host owners.
- Collection is permitted only at an admitted safepoint outside the borrowed
  continuation region. A region that needs collection is rejected during
  admission or exits before the collection request.

## Implementation order

1. Add immutable `DirectCallPlan` metadata and admission checks without
   changing execution.
2. Add structural tests for acyclic region cloning, nested direct-call
   mapping, parameter/result mapping, refusal of loops, effects, recursion,
   allocation, and invalid identities.
3. Lower one plan into the native baseline and keep the managed-call path as
   the exact fallback.
4. Run the complete Express-shaped HTTP and VJ Blog correctness gates,
   including cancellation, GC, host effects, and shutdown.
5. Acquire a fresh source/artifact qualification and a full equivalent
   sustained workload. Previous scores become historical when the package or
   binary changes.

## Acceptance

The change is accepted only when correctness is unchanged, continuation
entries measurably reduce synchronous managed-call handoffs on the fixed
workload, and no fallback, root, cancellation, or shutdown contract regresses.
Only a fresh ordinary product acquisition may determine whether throughput,
p95 latency, and CPU time improve.
