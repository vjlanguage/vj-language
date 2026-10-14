# Stage12.2 Task 04: Persist Direct Import Edges

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Persist canonical direct-import edges for the current entry graph into the Stage12.2 run-cache manifest.

## Deliverable

- code that records direct import edges by canonical module path for the current run graph

## Verification

- one focused command proving the generated manifest contains the expected direct edges for a representative multi-module program

## Status

Implemented and verified by
`VJ_ARTIFACT_ROOT=<debug-artifact> python3
scripts/checks/stages/check_stage12_2_import_edges.py`. The checker observed
five canonical direct edges and five reverse-dependency edges from the real
diamond fixture, rejected a transitive entry-to-leaf edge, and executed the
same fixture successfully through VM and native lanes.

## Out Of Scope

- reverse-dependency closure logic
