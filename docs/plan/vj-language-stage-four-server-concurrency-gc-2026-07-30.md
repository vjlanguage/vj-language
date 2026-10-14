# VJ Stage Four — Server Concurrency / Resource / GC Validation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-030.1`–`030.4`  
**Status:** Concurrent requests, cancellation, DB/socket cleanup, GC observation,
process restart handoff, and partial failure exercised on VM and native.
Limits/non-claims are `030.5`.

## Fixture

`tests/misc/testStageFourServerConcurrencyGc.vj`

| Subtask | Coverage |
|---|---|
| `030.1` | Three concurrent `task.spawn` requests + one `cancel` before pump |
| `030.2` | TCP accept/read/write/close; idle accept timeout; use-after-close; task/listener/db close |
| `030.3` | Allocation pressure + `std.gc` heap/live/`lastGcTimeUs`/`exportReport` observation |
| `030.4` | `process.run`/`spawn`/`wait`/`close` restart handoff + failed-task partial failure |

Observable line:

```text
STAGE4_SERVER_030 concurrent=3 cancelled=1 gcObserve=1 processRestart=1 partialFail=1 exit=0
```

## Entry point

```text
./scripts/checks/stages/check_vj_stage_four_server_concurrency_gc_vm_native.sh
```

## Forbidden

1. Interpreting `lastGcTimeUs` as a hard-real-time bound (`027.3`).
2. Claiming multi-host HA from the process restart handoff.
