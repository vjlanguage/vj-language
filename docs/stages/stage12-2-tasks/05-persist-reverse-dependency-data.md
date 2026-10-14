# Stage12.2 Task 05: Persist Reverse Dependency Data

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Persist enough reverse-dependency data to compute a dirty closure without reparsing the full graph first.

## Deliverable

- manifest data or derived cache records that expose reverse dependents per canonical module path

## Verification

- one focused command proving a representative module can enumerate its reverse dependents from persisted data alone

## Status

Implemented and covered by the same persisted import-graph checker as Task 04;
the `rdep` records are read from the generated manifest and compared against
the exact five-edge reverse graph without reparsing source for the assertion.

## Out Of Scope

- module rebuild execution
