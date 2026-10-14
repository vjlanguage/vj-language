# VJ-BOOT-019 — Tool ownership migration

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Promote formatter, fixture/test, benchmark, documentation, and release tools from shadow implementations to VJ sources of truth while retaining a verifiable fallback.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 019.1 | select promotion candidates | promotion table | each has stage coverage |
| 019.2 | move source ownership | VJ source owner | build references updated |
| 019.3 | retain C++/shell fallback | fallback command | induced failure recovers |
| 019.4 | run one full release cycle | promoted evidence | stage2/clean gates |
| 019.5 | remove approved duplicate only | deletion review | no hidden consumer |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | stage3 and promotion criteria |
| E1 | source/build ownership diff |
| E2 | tool positive/negative and fallback tests |
| E3 | stage and platform parity |
| E4 | complete release cycle consumes VJ tool |
| E5 | migration record and rollback result |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Production owner | VJ source is maintained owner | `planned` |
| Fallback | old path documented | `planned` |
| Release proof | one full cycle succeeds | `planned` |
