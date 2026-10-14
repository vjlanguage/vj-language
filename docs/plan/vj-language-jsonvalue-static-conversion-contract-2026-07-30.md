# VJ JsonValue Explicit Static-Type Conversion Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-015.2`  
**Status:** Contract defined and verified on top of `VJLANG-LT-015.1` and the
completed `JV-001`..`JV-008` product surface. Schema/default errors and product
config fixtures remain `VJLANG-LT-015.3`–`VJLANG-LT-015.4`.

## Scope

This contract locks how a `JsonValue` / `JsonValueOrNull` becomes a concrete
static type. It does not add a second conversion API, reopen soft `any → T`,
or invent `std.config`.

## Conversion rules

| Operation | Result |
|---|---|
| Implicit `JsonValue → int/string/bool/float/...` | Forbidden |
| Implicit `JsonValueOrNull → concrete T` | Forbidden |
| Explicit `value as T` where `T` is a JSON scalar, `object`, or admitted array shape | Required narrowing form |
| `jsonValue.fromAny(any) → JsonValueOrNull` | Explicit ingress from bare `any` |
| Soft field projection `object.field → concrete T` | Forbidden (existing value-type boundary) |

Rules:

1. `JsonValue` is assignable to `JsonValue` and `JsonValueOrNull` without casts.
2. Assignment into a concrete static target (`int`, `string`, `bool`, `float`,
   named structs that are not the JSON wire union) requires an explicit `as T`
   or a typed helper owned by `std.json` / product code.
3. `fromAny` is the only public `any → JsonValueOrNull` ingress in `std.jsonValue`.
   Non-JSON kinds become `null`; they do not soft-coerce.
4. Runtime mismatch of `as T` follows the existing `as`-cast reject path; it must
   not invent a second JsonValue-specific soft convert.
5. No duplicate typed `JsonValue.toInt` / `toString` surface is justified while
   `as T` and `std.json` path getters already cover product call sites
   (`VJLANG-FOUNDATION-004` dynamic-boundary tax).

## Evidence fixtures

| Fixture | Expectation |
|---|---|
| `tests/misc/testJsonValueExplicitAsCast.vj` | exit 0 — explicit `as T` + `fromAny` |
| `tests/misc/testJsonValueImplicitAssignForbidden.vj` | exit 1 — soft assign rejected |
| `tests/misc/testJsonValueModuleContract.vj` | exit 0 — wire union shape |
| `tests/misc/testAnyAsCastNarrowContract.vj` | exit 0 — shared `as` path |

## Non-goals

- Schema / unknown-field / default policy (`VJLANG-LT-015.3`)
- Product configuration fixtures (`VJLANG-LT-015.4`)
- New TOML/YAML/INI or `std.config` modules
- Reopening implicit dynamic conversion

## Verification

```bash
python3 scripts/checks/language/check_vj_jsonvalue_static_conversion_contract.py
./scripts/checks/language/check_vj_jsonvalue_static_conversion_vm_native.sh
```
