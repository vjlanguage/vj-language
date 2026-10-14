# VJ Stage Four — Server Observable Outputs and Protocol Fixtures

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-029.1`  
**Status:** Observable outputs and local protocol fixtures defined for the
Stage Four durable server. VM/native comparison is `029.2`.

## Scope

Lock what must be comparable across VM and native for
`tests/misc/testStageFourServerProduct.vj`. This is a **local line protocol**,
not HTTP.

## Observable outputs

| Signal | Happy path | Failure path |
|---|---|---|
| Process exit | `0` | Still `0` when failures are handled inside the fixture |
| TCP success reply | Exact bytes `OK 201` | — |
| TCP error reply | — | Exact bytes `ERR 500` |
| Accept timeout | — | `acceptTcp(..., 0)` → `null`; listener remains closable |
| Task success | `waitFor` returns `201` | — |
| Task not-found | `waitFor` returns `404` | — |
| Task handler error | — | `waitFor` throws `"request failed"`; mapped to status `500` |
| Log admitted | `level=info`, `logger=server`, `fields.token="[REDACTED]"` | — |
| Log auth/failure | `level=error`, secret leaves `"[REDACTED]"`, `passwordHash` preserved | error request log also redacts `token` |
| Shutdown | tasks → listener → db closed; temp config tree removed | same order after partial failure |

## Protocol fixture (non-HTTP)

| Field | Value |
|---|---|
| Transport | `std.socket` TCP loopback |
| Request unit | UTF-8 route string (`/users`, `/error`, …) |
| Response unit | UTF-8 status line (`OK <n>` or `ERR <n>`) |
| Framing | Single write/read per request (no headers, no chunking) |
| Bind | `127.0.0.1` with ephemeral port `0` from config |

## Evidence anchors

| Kind | Location |
|---|---|
| Fixture | `tests/misc/testStageFourServerProduct.vj` |
| Requirements | `docs/plan/vj-language-stage-four-server-fixture-requirements-2026-07-30.md` |
| Failure injection | `docs/plan/vj-language-stage-four-server-failure-injection-2026-07-30.md` |
| Regression gate | `make check-vj-stage-four-server` |

## Forbidden

1. Treating this protocol as HTTP/Express acceptance.
2. Softening exact reply strings without updating `029.2` comparison.
3. hard-real-time or QPS claims from these observables.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_server_observables_contract.py
```
