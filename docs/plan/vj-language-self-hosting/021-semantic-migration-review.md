# VJ-BOOT-021 — Semantic-analysis migration review

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Use evidence to decide whether semantic/type analysis remains C++-owned, moves to VJ, or splits into VJ orchestration and a C++ low-level owner. This task is an evaluation by default and does not perform an automatic migration.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 021.1 | measure compile/memory/diagnostic baseline | benchmark baseline | repeatable measurements |
| 021.2 | define migration seam | API/IR boundary | private types excluded |
| 021.3 | prototype selected semantic slice | shadow implementation | differential tests |
| 021.4 | evaluate generic/error/incremental behavior | decision report | failure cases covered |
| 021.5 | decide migrate/retain/split | signed decision | rollback/owner named |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | frontend ownership and semantic baseline |
| E1 | seam prototype and API contract |
| E2 | type errors, generics, imports, nullability negatives |
| E3 | performance, memory, downstream parity |
| E4 | real compiler/workflow release rehearsal |
| E5 | decision record; no migration if insufficient |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Measured | baseline and candidate comparable | `planned` |
| Decided | migrate/retain/split explicit | `planned` |
| Safe | no ownership change without rollback | `planned` |
