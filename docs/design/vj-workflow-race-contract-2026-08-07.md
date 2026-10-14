# VJ Workflow `race firstSuccess` Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted design; immediate source-to-adapter slice complete; durable replay deferred
**Date:** 2026-08-07
**Owner:** VJ Workflow language and structured runtime

## Scope

The first `race` slice accepts only:

```vj
race firstSuccess:
    readPrimary
    readReplica
```

`race first`, `race allFail`, result aggregation, nested suspension, and
durable replay are separate follow-up work. A normal VJ block remains
sequential; `race` is the only source construct covered here.

## Source and IR contract

- `race firstSuccess:` has at least two direct child scopes.
- Each direct statement becomes one ordered `BRANCH` child block of one
  versioned `RACE` Workflow IR operation.
- The IR carries the fixed `FIRST_SUCCESS` policy explicitly. It must not use
  a magic activity binding or an overloaded `PARALLEL` operation.
- A malformed policy, a one-child race, duplicate child ownership, or a race
  without `BRANCH` children is rejected before execution.

## Runtime contract

1. All branch scopes are started under one race scope, subject to the declared
   worker limit.
2. The first branch that reaches successful terminal completion atomically
   becomes the winner. Its source-order index is recorded as durable state.
3. Once a winner exists, the runtime requests cancellation for every unfinished
   loser child scope. The cancellation request identifies the race operation,
   child index, and execution context.
4. A loser that is already inside a non-cancellable host effect may finish that
   effect, but it cannot publish later workflow work or replace the winner.
   Host effects used in a race must therefore have a cancellation/idempotency
   contract.
5. If every branch fails before a winner is selected, the race fails. Failure
   reporting is deterministic: the lowest source-order failing child is the
   representative failure.
6. A race with a suspended child is not accepted by the first slice. It must
   fail validation rather than silently waiting for a loser or inventing a
   resume policy.

## Required runtime ABI

The existing operation-level `request_cancel` callback is insufficient because
it cannot identify one loser. The race slice adds a child-scope cancellation
callback and a winner-query API. VM and native adapters must forward the same
operation ID and child index, and the transition/audit sinks must record both
winner selection and loser-cancellation requests.

## Current implementation boundary

The first implementation step is deliberately limited to validated Workflow IR
executed by the generic structured runtime:

- IR ABI v5 has a distinct `RACE` operation with the explicit
  `FIRST_SUCCESS` policy and two-or-more `BRANCH` children.
- The immediate runtime records the atomic winner through
  `vj_workflow_runtime_selected_race` and invokes the child-scoped cancellation
  callback for each non-winning branch at winner selection, before waiting for
  any already-running host effect to return.
- Race branches containing `wait`, `awaitEvent`, or `timeout` are rejected;
  their durable child-frame state is not implemented yet.
- RD and LL(*) parsers now accept only the indentation-based
  `race firstSuccess:` form and create a dedicated `RACE` AST control node;
  brace form is rejected to preserve the first-slice grammar contract.
- Semantic analysis enforces at least two direct branches. Native source
  lowering emits the versioned `RACE/FIRST_SUCCESS/BRANCH+` IR shape through
  the same compiler path as the other workflow controls.
- VM and native adapters execute this immediate slice and provide the scoped
  cancellation callback; VM deliberately uses one execution lane because a VM
  instance is not concurrent. When every immediate child fails, the runtime
  records the lowest source-order failing child through
  `vj_workflow_runtime_failed_race`, independent of completion timing.
  Transition audit records, durable snapshots, and replay remain pending. This
  boundary must not be described as fully durable `race` support.

## Acceptance evidence

- RD and LL(*) parse-equivalent positive and negative source fixtures.
- Semantic rejection for unsupported policies, one branch, and suspending
  branches.
- IR validation for the `RACE/FIRST_SUCCESS/BRANCH+` shape.
- VM and native tests: first successful branch wins, losers receive scoped
  cancellation, all-fail is deterministic, and child-index audit data agrees.
- Artifact digest includes policy and branch blocks.
- Replay work is explicitly deferred until winner and loser states are stored
  in the runtime snapshot format.
