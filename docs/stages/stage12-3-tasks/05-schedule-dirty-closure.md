# Stage12.3 Task 05: Schedule Dirty Closure By Dependency Levels

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

Status: complete

## Objective

Feed Stage12.2 dirty modules into the worker pool using dependency-safe
topological levels.

## Output

- Ready-level scheduler
- API metadata publication between levels
- Deterministic artifact ordering

## Acceptance

- Independent modules in one level run concurrently.
- A module never starts before all required dependency interfaces are ready.
- Cycles and missing dependencies fail with actionable diagnostics.
- Scheduler tests cover chain, diamond, independent siblings, and cycle cases.

## Implemented So Far

- The dirty subgraph is derived from canonical direct-import edges.
- Ready dependency levels are submitted in deterministic path order.
- A level is drained and its artifacts are published before the next level is
  submitted.
- A cycle in the pending closure fails instead of silently compiling in an
  unsafe order.

The scheduler is owned by `include/vj/dirty_scheduler.hpp` and
`src/compiler/dirty_scheduler.cpp`. `test-dirty-scheduler` covers chain,
diamond, independent siblings, and cycle rejection; the vjblog cold graph
also proves 21 deterministic dependency levels in the real product path.
