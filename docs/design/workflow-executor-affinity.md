# Workflow Executor Affinity Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Model

Each scheduled task has either no affinity or one exact `resourceAffinity`
label. Each healthy executor advertises a set of labels. A task with no label
may be claimed by any healthy executor; a labelled task may be claimed only by
an executor that advertises the exact label.

## Invariants

- Affinity is persisted with the task before it becomes claimable.
- Claim checks executor health and affinity in the same transaction that writes
  the lease token.
- A lease never transfers affinity ownership. Recovery returns the task to
  ready state with its original affinity unchanged.
- Connector discovery describes capabilities only; it does not satisfy an
  affinity or choose an executor.

## Scope

The first local implementation supports exact labels only. Resource quantities,
multi-label expressions, and remote placement are deferred to distributed
executor work.
