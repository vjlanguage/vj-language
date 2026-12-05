# VJ Stage Four — Server Product Fixture Implementation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-028.2`  
**Status:** Smallest complete durable server product implemented against
`028.1`. Failure injection remains `028.3`.

## Deliverable

| Item | Path |
|---|---|
| Program | `tests/misc/testStageFourServerProduct.vj` |
| Requirements | `docs/plan/vj-language-stage-four-server-fixture-requirements-2026-07-30.md` |
| Gate | `scripts/checks/stages/check_vj_stage_four_server_product_vm_native.sh` |

## Covered requirements

1. Config JSON + `VJ_SERVER_CONFIG_PORT` overlay (`std.fs` / `std.json` / `std.env`)
2. In-process log records with `token`/`password` redaction (`016` shape)
3. TCP loopback listen/connect/accept/read/write/close (`std.socket`)
4. SQLite seed + request path count (`std.db`)
5. Task success / not-found / handler-error admission (`std.task`)
6. Shutdown: tasks → listener → database; temp config tree removed

## Verification

```text
./scripts/checks/stages/check_vj_stage_four_server_product_vm_native.sh
```
