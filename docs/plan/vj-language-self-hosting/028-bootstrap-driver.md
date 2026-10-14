# VJ-BOOT-028 — Bootstrap driver

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Implement one explicit driver for stage selection, source/dependency pinning,
triple control, compiler identity, manifests, differential gates, and release
artifacts. The driver must not depend on the compiler it is building.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 028.1 | define driver input schema | config/manifest contract | all inputs are explicit and consume the stage matrix |
| 028.2 | implement stage invocation | driver command | stage identity is logged |
| 028.3 | enforce PATH/source-tree isolation | purity checks | unexpected compiler rejected |
| 028.4 | integrate differential/release gates | driver pipeline | failure stops promotion |
| 028.5 | retain minimal stage0 fallback | fallback entrypoint | driver-independent recovery |
| 028.6 | separate contract freeze from driver execution | bootstrap lifecycle note | stage0 artifact definition does not depend on the driver being complete |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | stage0 artifact, component matrix, ABI contract |
| E1 | driver source and configuration schema |
| E2 | wrong compiler, missing input, wrong target negatives |
| E3 | stage1/stage2 driver runs with complete manifests |
| E4 | clean release rehearsal uses the driver |
| E5 | driver identity and rollback procedure documented |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Explicit | one auditable stage entrypoint | `planned` |
| Pure | no accidental PATH or source-tree compiler | `planned` |
| Recoverable | independent stage0 fallback works | `planned` |
