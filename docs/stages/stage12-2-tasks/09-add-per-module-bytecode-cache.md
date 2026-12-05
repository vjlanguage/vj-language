# Stage12.2 Task 09: Add Per-Module Bytecode Cache

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

## Objective

Teach `vj run` cache to read and write per-module `.vjbc` artifacts keyed by canonical path and fingerprints.

## Deliverable

- per-module bytecode cache read/write support integrated into the run pipeline

## Verification

- one focused command proving an unchanged module reuses its cached `.vjbc` artifact instead of recompiling

## Evidence

`$VJ_ARTIFACT_ROOT/bin/vj run --prepare-module-cache vjblog/app.vj` reused 203 of 204 artifacts after a leaf-source edit.

## Out Of Scope

- linking mixed clean and dirty modules yet
