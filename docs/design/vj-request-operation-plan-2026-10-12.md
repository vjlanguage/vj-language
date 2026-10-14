# Request Operation Plan and Suspension Boundary

## Problem

The current native tier accepts only a fully synchronous call graph. A route or
middleware function with an asynchronous signature is rejected by
`native_direct_call_eligible`, even when most of its body is ordinary typed
work. The caller then creates a managed child frame and re-enters the generic
checked scheduler. On the VJ Blog c64 diagnostic this produces repeated
checked dispatch, call setup, value transfer, and frame retirement for every
request. Database awaits are part of this path, but are not its complete cost.

The replacement must preserve suspension semantics while removing the generic
managed frame from the non-suspending portion of an admitted call.

## Target model

Each admitted function receives one immutable request operation plan containing:

- typed parameter and result slots;
- direct native operations for scalar, aggregate, host, and call instructions;
- an explicit suspension table for database, filesystem, network, cancellation,
  collection, and shutdown effects;
- a continuation program counter and live-root map for every suspension point;
- a deoptimization record that can reconstruct the checked frame only when a
  plan operation is rejected or invalidated.

The plan is published with the checked program and restored from its artifact.
It is never rebuilt for an HTTP request. Request execution allocates a bounded
activation from the scheduler's owner and runs plan operations directly. A
non-suspending call remains in that activation even when the enclosing function
has an asynchronous result type. At a proven suspension point, the activation
publishes its continuation and roots once, yields to the existing effect
service, and resumes at the recorded operation without creating a second
generic child frame.

## Ownership and invariants

1. The checked program owns immutable plans, signatures, suspension tables, and
   invalidation identities.
2. The scheduler owns each live activation, its continuation state, and its
   root set. An activation is never accessed by a worker thread.
3. Host services may borrow an activation only during one owner-thread call and
   may retain only an authenticated task/continuation handle.
4. Before suspension, every live value is represented in the plan's root map;
   no borrowed slot or native temporary survives the yield.
5. Completion, cancellation, collection failure, and shutdown consume a
   continuation exactly once. Repeated settlement is a product error.
6. A plan operation that cannot prove its typed preconditions returns a
   deoptimization result. The scheduler reconstructs the checked frame from
   the plan's published state; it does not guess or silently retry native code.
7. Writes, transactions, unbounded reads, and host operations with unknown
   blocking behavior remain explicit effect boundaries. Only bounded,
   non-suspending operations may run directly in the activation.

## Migration order

1. Add an immutable `ComponentRequestOperationPlan` to
   `CheckedComponentProgram`, including async call edges and suspension/root
   records. Serialize and authenticate it in the checked artifact.
2. Add an owner-thread activation to `ComponentJobScheduler`. Implement direct
   execution for an async function until its first admitted effect or return.
3. Reuse the existing effect services and task identity at suspension. Resume
   the same activation through the plan instead of `enter_call_impl` and a
   managed child frame.
4. Migrate the HTTP dispatch, policy middleware, public read routes, and
   metadata routes. Keep the old managed child path behind a temporary internal
   deoptimization boundary only during migration.
5. Add lifecycle, cancellation, GC, allocation-failure, contention, and
   shutdown gates for both direct completion and suspension/resume.
6. Remove the old managed child fallback for plan-covered functions after all
   gates pass. Do not retain a compatibility selector or benchmark-only path.

## Current owner seam

The current implementation has two coupled owners that must be separated before
the replacement can be inserted safely:

- `ComponentJobScheduler::Slot` owns the ready/waiting queue state and the
  producer Task identity for an asynchronous child;
- `ComponentJobFrames::AsyncPreparation` owns a second
  `ComponentJobFrames`, whose root record owns the producer and whose frame is
  advanced by `run_inline_child`.

`commit_slot` advances the parent cursor only after the child producer and Task
  have been authenticated. This ordering is correct and must remain an
  invariant during migration. The first structural change is therefore to move
  producer state from the single `ComponentJobFrames::producer_` field into the
  owning frame record, then introduce an activation record that can carry that
  producer without constructing a second `ComponentJobFrames`. Only after that
  ownership move can the scheduler slot and activation be fused. Reusing the
  existing child object or merely widening native eligibility would preserve the
  old execution protocol and is not the target design.

## Acceptance

Correctness must pass for `/health`, `/api/posts`, and `/api/metadata`, including
headers, bodies, database effects, cancellation, collection, and clean
shutdown. A diagnostic run must show that plan-covered calls no longer enter
`enter_call_impl` for their non-suspending segments, while asynchronous effects
still suspend and resume through the same task identity.

The unchanged ten-pair, 100,000-request, concurrency-64 source workload is the
performance gate. The change is useful only if it lowers CPU per validated
response and p95 latency without reducing response equivalence or lifecycle
correctness. Startup and checked-artifact measurements must be reacquired after
the plan is serialized.
