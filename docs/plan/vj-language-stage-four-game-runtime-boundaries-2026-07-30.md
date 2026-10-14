# VJ Stage Four — Game Runtime Boundaries

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-032.1`–`032.4`  
**Status:** Frame/alloc observation, GC diagnostic boundaries, background-task
shutdown, and native host integration surface validated. Non-guarantees are
`032.5`.

## Fixture

`tests/misc/testStageFourGameRuntimeBoundaries.vj`

| Subtask | Coverage |
|---|---|
| `032.1` | Per-frame allocation work; heap/live observations across 4 frames |
| `032.2` | `std.gc` metrics/`exportReport` at frame edges (diagnostic-only; no VJ collect API) |
| `032.3` | Background asset load + cancel + deterministic score + ordered `close` |
| `032.4` | Headless host boundary: no graphics/audio imports; VM/native gate is the proof |

## Entry point

```text
./scripts/checks/stages/check_vj_stage_four_game_runtime_boundaries_vm_native.sh
```

## Forbidden

1. Treating observed `lastGcTimeUs` as a frame budget.
2. Claiming graphics/audio host integration from this fixture (`033`).
