# Stage12.2 Task 16: Prove Exported-API Incrementality

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Prove one exported-API edit expands the dirty closure correctly and still avoids unrelated whole-entry recompilation.

## Deliverable

- one focused regression proof for exported-API dirty-closure widening

## Verification

- one representative command or test showing the changed module and its reverse dependents rebuild while unrelated modules stay reused

## Evidence

Adding a temporary export to `paging.vj` caused a 30-module dirty closure while retaining 174 cached artifacts, then the probe was removed and the cache restored.

## Out Of Scope

- final closure audit
