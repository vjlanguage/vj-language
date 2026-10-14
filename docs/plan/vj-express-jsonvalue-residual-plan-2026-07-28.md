# VJ Express / JsonValue Residual Closure Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-28  
**Status:** Complete (`JVX-001`..`JVX-004` verified)  
**Authority:** Finite Express wire residuals after `JV-001`..`JV-008`. Does
**not** reopen soft `any → T`, callable recovery, open-object `unknown→T`,
`null | T` parser work, D08, or `std/json` full any rewrite.

**Stop rule:** Loop stops only when every `JVX-*` task below is checked with
evidence.

## Locked out of scope

| Item | Rule |
| --- | --- |
| Soft `any → T` / `unknown → T` | Forbidden |
| Callable recovery policy | Locked residual (separate plan) |
| Leading `null \| T` | Locked (use `T?`) |
| D08 escape analysis | Deferred |
| Full `std/json` API rewrite | Out of scope (optional later) |

## Ordered tasks

- [x] **JVX-001** `middlewareChainCore` entries → `JsonValueOrNull`  
  **Evidence (2026-07-28):** `middlewareEntriesValue` / `*FromRecords` return
  `JsonValueOrNull`; facades forward without double-`fromAny`.
  `testMiddlewareChainNativeValueContract` + `testMiddlewarePublicChainContract`
  exit 0.

- [x] **JVX-002** `createRequest(event)` off bare `any`  
  **Evidence (2026-07-28):** `createRequest(event: JsonValueOrNull)`;
  `testRequestWithParamsTypedContract` uses `fromAny` for `parseValue` ingress;
  `testRequestBodyValueContract` exit 0; `rg 'event: any' stdlib/express` none.

- [x] **JVX-003** Template expression / truthiness / display off bare `any`  
  **Evidence (2026-07-28):** Template eval/path/display/config paths use
  `JsonValueOrNull`. `testTemplateRenderer` + `testTemplateConfigTypedContract`
  exit 0.

- [x] **JVX-004** Express `any` gate closeout  
  **Evidence (2026-07-28):** `MockResponse.headersSent` → `JsonValueOrNull`.
  ```bash
  rg -n '\bany\b' stdlib/express --glob '*.vj'   # none
  $VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModResponseHelpers.vj --no-cache  # 0
  $VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit obj -o /tmp/vjblog_jvx.o --no-cache  # 0
  ```

## Status snapshot

| Task | State |
| --- | --- |
| JVX-001 | Complete |
| JVX-002 | Complete |
| JVX-003 | Complete |
| JVX-004 | Complete |

**Next:** None in this plan. Callable recovery / `null` union / `std/json` any
API / D08 remain locked or other-owner.
