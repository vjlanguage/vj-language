# Stage12.2 Task 10: Relink Entry From Module Cache

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Load the executable entry artifact and reused module bytecode as one VM module graph. The linker cannot safely merge independently compiled modules because it duplicates functions and loses module initialization ownership.

## Deliverable

- one VM module-graph loader that consumes per-module cache artifacts instead of a monolithic entry rebuild artifact

## Verification

- one focused command proving a representative multi-module entry executes correctly with dependency initialization in import order

## Evidence

`VJ_RUN_CACHE_DEBUG=1 $VJ_ARTIFACT_ROOT/bin/vj run --watch vjblog/app.vj` loaded 204 cached modules, initialized 203 dependencies, and started the blog server on port 3101.

## Out Of Scope

- dirty-closure planning rules
