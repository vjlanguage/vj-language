# VJ-BOOT-026 — Long-term C++/VJ boundary review

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

After at least one self-hosted release cycle, use performance, stability, ABI, maintainability, and bootstrap complexity to decide which C++ components remain permanent owners and which may migrate further.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 026.1 | collect one-cycle production evidence | metrics/reliability report | stage/release gates complete |
| 026.2 | review runtime/compiler boundaries | boundary report | owners/contracts listed |
| 026.3 | evaluate optional GC/runtime migration | prototype or retain decision | no pointer/ABI shortcut |
| 026.4 | evaluate backend/native migration | feasibility report | codegen/perf/platform evidence |
| 026.5 | publish final boundary decision | signed decision record | next tasks explicitly scoped |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | VJ-BOOT-019..025 closure evidence |
| E1 | boundary metrics, ABI, performance, maintenance reports |
| E2 | failure-injection and rollback tests |
| E3 | VM/native, platform, release, bootstrap comparison |
| E4 | one complete self-hosted release cycle |
| E5 | final owner map and approved follow-up plans |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Evidence-based | decision uses measured data | `planned` |
| Stable | permanent owners/contracts named | `planned` |
| Bounded | follow-up tasks do not reopen whole project | `planned` |

## Failure and rollback

If the evidence does not support further migration, closing this task with
`retain C++` is valid. The goal is a durable boundary, not a maximum VJ line
count.
