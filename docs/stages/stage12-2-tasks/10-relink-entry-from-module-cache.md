# Stage12.2 Task 10: Relink Entry From Module Cache

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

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
