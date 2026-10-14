# Stage12.2 Task 14: Switch Watch To Incremental Planner

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Switch `vj run --watch` recompilation from unconditional root rebuild to the same dirty-closure planner used by direct `vj run`, then apply the new bytecode in the existing VM.

## Deliverable

- watch-mode reload path wired to the Stage12.2 incremental planner
- the listening server and VM remain alive during a successful reload

## Verification

- one focused watch-mode command proving incremental planning and in-process bytecode replacement after a leaf edit

## Evidence

After the first changed-module pass establishes the persistent graph, a second source-only `paging.vj` edit reloads one module without entry parsing or whole-graph semantic analysis, then rebuilds one artifact and reuses 203.

## Out Of Scope

- final closure proof
