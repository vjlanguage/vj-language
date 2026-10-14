# VJ Stage Four — Server Concurrency/GC Limits (Non-Claims)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-030.5`  
**Status:** Limits recorded without overstating guarantees. Completes
`VJLANG-LT-030`.

## What the 030 fixture proves

1. Owner-queue concurrent admission of a small number of request tasks.
2. Single-winner cancellation of a pending request task.
3. Explicit DB/socket cleanup and fail-closed use-after-close.
4. Host-local GC diagnostic readability under mild allocation pressure.
5. Argv-only child process run/spawn/wait/close as a restart **handoff shape**.
6. Partial failure of one task does not prevent closing remaining handles.

## Limits / Non-claims

| Topic | Limit |
|---|---|
| Concurrency | Owner-pumped tasks only; not OS-thread fan-out or work-stealing |
| Cancellation | Does not auto-close captured DB/socket handles (`019` retain-not-close) |
| GC | Observations only; no hard-real-time pause or frame bound (`027.3`) |
| Process restart | Local argv child handoff; not HA, rolling upgrade, or multi-host failover |
| Throughput | No QPS/FPS claim from this fixture (`026.5`) |
| HTTP | Still out of scope for Stage Four server product identity |

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_server_concurrency_gc_limits_contract.py
./scripts/checks/stages/check_vj_stage_four_server_concurrency_gc_vm_native.sh
```
