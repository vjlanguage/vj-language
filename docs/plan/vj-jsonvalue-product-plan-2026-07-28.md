# VJ JsonValue Product Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-28  
**Status:** Complete (`JV-001`..`JV-008` verified)  
**Authority:** This document owns the finite work to replace intentional wire
`any` with a product `JsonValue` surface. It does **not** reopen closed
`VLDD-*` tasks or soft `any → T`.

**Priority context:** After VLDD-001..040, remaining language-product gaps are:

1. **wire `any` → JsonValue** (this plan — complete)
2. **callable recovery** (later; keep locked until a finite owner task)
3. **open-object `unknown` projection** (keep locked; DX via helpers/decode)

## Locked contracts (carry forward)

| Rule | Result |
| --- | --- |
| Implicit `any → T` (`T ≠ any`) | Forbidden |
| Implicit `JsonValue → int/string/bool/...` | Forbidden |
| Open `object` field → concrete `T` | Forbidden (VLDD-002) |
| Callable literal recovery | Remains documented residual until its own plan |
| Escape analysis (D08) | Deferred non-goal |
| Leading `null \| T` type-alias form | Forbidden (JV-003); use `T?` |

## Product shape

```text
JsonValue       = bool | int | float | string | object | [JsonValue]
JsonValueOrNull = JsonValue?
```

Null uses `JsonValue?` because a leading `null | ...` union is not a stable
top-level parser form (`JV-003` locked).

Recursive `export type JsonValue = ... | [JsonValue]` is supported after the
JV-002 import-path fix (no private-inner alias required).

## Ordered tasks

- [x] **JV-001** Land `std/jsonValue` + contract fixtures  
  **Verify:**
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testJsonValueModuleContract.vj --no-cache`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testJsonValueImplicitAssignForbidden.vj --no-cache` (exit 1)

- [x] **JV-002** Fix direct recursive `export type` module segfault  
  **Evidence (2026-07-28):** Importing recursive exported aliases re-resolved
  AST bodies on every name lookup and stack-overflowed. Fixed by reusing
  resolved defining-module alias `Type*` and never re-entering alias body
  resolution from `type_checker_resolve_type` / module name lookup.
  `tests/misc/testRecursiveExportTypeAliasImport.vj` exit 0; `std/jsonValue`
  simplified to direct recursive export; vjblog `--emit obj` exit 0.

- [x] **JV-003** Stabilize `null | ...` union parsing  
  **Evidence (2026-07-28):** Locked `JsonValue?` / `T?` as the null form.
  Leading `null | T` fails parse (`testNullLeadingUnionAliasForbidden` exit 1).
  Valid `testJsonValueOrNullQuestionForm` exit 0.

- [x] **JV-004** Array-literal adoption into `[JsonValue]`  
  **Evidence (2026-07-28):** Nested/binary unions hid the `[JsonValue]`
  variant from expected-context adoption. `expected_array_type_for_literal`
  now walks nested unions for a unique array variant. Fixture
  `testJsonValueArrayLiteralAdoption` exit 0 (`let v: JsonValue = [1, "x", {}]`).
  Soft scalar / `any → T` still forbidden (forbid fixture exit 1).

- [x] **JV-005** Express wire migration slice A (`sendJson` / `sendJsonp`)  
  **Evidence (2026-07-28):** `sendJson`/`sendJsonp`/`sendJsonPayload` and
  `ResponseFormatHandlers.json` use `JsonValueOrNull`; ingress via
  `jsonValue.fromAny`. `testModResponseHelpers` exit 0; vjblog emit obj 0.

- [x] **JV-006** Express wire migration slice B (request `*Value` getters)  
  **Evidence (2026-07-28):** `Request.bodyValue` and request `*Value`
  getters/parsers use `JsonValueOrNull`. Cross-module identity for imported
  alias fields fixed. `testImportedAliasStructFieldIdentity` + response helpers
  + vjblog `--emit obj` exit 0.

- [x] **JV-007** Express error/details + settings/locals policy  
  **Evidence (2026-07-28):** `HttpError.details`, settings/locals getters,
  middleware/runtime error details, `middlewareEntriesValue`, and
  `formatResponse` handlers use `JsonValueOrNull`. Transport ingress
  `createRequest(event: any)` retained.

- [x] **JV-008** Docs honesty (`types.md` + Express README)  
  **Evidence (2026-07-28):** `docs/design/types.md` lists JsonValue;
  `stdlib/express/README.md` signatures updated; Valid/Invalid JsonValue
  fixtures cited.

## Non-goals

- Soft reopen of `any → T` / `unknown → T`
- Callable-recovery removal (separate plan)
- Escape analysis / D08
- Portable release / WFC product tasks

## Status snapshot

| Task | State |
| --- | --- |
| JV-001 | Complete |
| JV-002 | Complete |
| JV-003 | Complete |
| JV-004 | Complete |
| JV-005..008 | Complete |

**Next:** None in this plan. Callable recovery and open-object `unknown`
projection remain locked until a new finite owner plan.
