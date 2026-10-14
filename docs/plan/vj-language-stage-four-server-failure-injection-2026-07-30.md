# VJ Stage Four — Server Failure Injection and Recovery

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-028.3`  
**Status:** Failure injection and recovery paths added to
`tests/misc/testStageFourServerProduct.vj`. VM/native + clean-env remain
`028.4`.

## Injected failures

| # | Failure | Recovery / observation |
|---|---|---|
| 1 | Handler `throw` on `/error` over TCP | Caught at admission boundary; client receives `ERR 500`; process continues; error log record redacts `token` |
| 2 | `acceptTcp(listener, 0)` with no client | Returns `null`; listener remains usable/`close`-able |
| 3 | Failed task admission then leftover handle | Remaining task/listener/db still close in shutdown order |

## Non-claims

These paths do not claim hard-real-time recovery latency, multi-host HA, or
production HTTP error-protocol compatibility.

## Verification

```text
./scripts/checks/stages/check_vj_stage_four_server_product_vm_native.sh
```
