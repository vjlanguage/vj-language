# Historical Workflow Executor Affinity Proposal

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical design proposal. The current repository source
> does not implement task resource labels or affinity-aware executor claims.

## Proposed Model

Each scheduled task has either no affinity or one exact `resourceAffinity`
label. Each healthy executor advertises a set of labels. A task with no label
may be claimed by any healthy executor; a labelled task may be claimed only by
an executor that advertises the exact label.

## Proposed Invariants

- Affinity is persisted with the task before it becomes claimable.
- Claim checks executor health and affinity in the same transaction that writes
  the lease token.
- A lease never transfers affinity ownership. Recovery returns the task to
  ready state with its original affinity unchanged.
- Connector discovery describes capabilities only; it does not satisfy an
  affinity or choose an executor.

## Scope

The proposal scoped an initial implementation to exact labels. Resource
quantities, multi-label expressions, and remote placement were deferred to
distributed-executor work. These are proposal boundaries, not current runtime
capabilities or deferred implementation commitments.
