# Stage12.2 Task 11: Implement Leaf Dirty Closure

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Implement dirty-closure planning for source edits so a leaf-module content change rebuilds the changed module and no unrelated clean sibling modules.

## Deliverable

- one dirty-closure planner that handles same-module content edits correctly

## Verification

- one focused command proving a leaf edit rebuilds only the changed module closure and reuses clean sibling module artifacts

## Evidence

A reversible comment edit in `vjblog/src/services/paging.vj` produced `changed=1`, `dirty=1`, `rebuilt=1`, and `reused=203` under `vj run --watch vjblog/app.vj`.

The focused `VJ_ARTIFACT_ROOT=<debug-artifact> python3
scripts/checks/stages/check_stage12_2_leaf_dirty_closure.py` gate now exercises
the current split-cache layout. A real diamond fixture rebuilt exactly one
edited leaf (`rebuilt=1`, `reused=58` including installed modules), preserved
the four clean local module artifact mtimes, retained a valid linked artifact,
and ran successfully through VM and native lanes.

## Status

Implemented and verified.

## Out Of Scope

- exported-API widening
