# VJ Serialization Schema, Nullability, and Defaults Policy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-015.3`  
**Status:** Policy defined on top of `VJLANG-LT-015.1` and `VJLANG-LT-015.2`.
Product configuration fixtures remain `VJLANG-LT-015.4`; broader
VM/native/docs closure remains `VJLANG-LT-015.5`.

## Scope

This contract locks how JSON-shaped values handle schema-shaped failures,
unknown fields, nullability, and defaults at the public `std.json` /
`std.jsonValue` boundary. It does not add a JSON Schema engine, TOML/YAML,
or `std.config`.

## Failure styles

| Situation | Admitted product response |
|---|---|
| Invalid JSON text at `parse` / `isValid` | Fail-closed validity (`isValid` → `false`); `parse` collapse to empty document text is a failure shape, not a valid empty object claim |
| Non-JSON kind at `fromAny` | `null` (`JsonValueOrNull`) |
| Soft `JsonValue → concrete T` | Compile error (015.2) |
| Runtime `as T` kind mismatch | Existing cast reject / throw path |
| Missing object field on typed getter | Fail-soft collapse (`""` / `0` / `false`) unless a `*Default` helper is used |
| Missing/wrong-type/null on `*Default` helper | Caller-provided `default_value` |
| Product-required field absent | Caller must check `hasObjectField` / `nodeType` and `throw` or return an ordinary error value |

There is no first-class `JsonSchemaError` type and no automatic struct-decode
validator in this wave. Hard schema failure is ordinary VJ control flow
(`throw`/`catch` or returned error values) owned by product code
(`VJLANG-FOUNDATION-008`).

## Unknown fields

1. JSON objects are open bags. Extra keys are preserved and readable.
2. There is no public `rejectUnknownFields` / closed-object decode API.
3. Products that need a closed key set must enumerate expected keys explicitly
   (for example with `hasObjectField`) rather than relying on silent
   rejection.
4. Unknown keys must not be rewritten into `any` soft assignment into concrete
   struct fields.

## Nullability

1. JSON null at the wire layer is `JsonValueOrNull` / `null`, not a concrete
   scalar.
2. Object fields whose value is JSON null have `nodeType(...) == "null"`.
3. Typed getters and `*Default` helpers treat JSON null as a non-matching
   value for the requested concrete kind (same class as missing/wrong-type for
   defaulting purposes).
4. Required non-null fields are a product check: presence plus non-null kind.
5. Leading `null | T` type aliases remain forbidden; use `T?`
   (`JsonValueOrNull = JsonValue?`).

## Defaults

1. Explicit defaulting is owned by `std.json` helpers ending in `Default`
   (for example `objectGetIntDefault`, `readObjectStringDefault`,
   `arrayGetValueDefault`).
2. Non-`Default` typed getters may collapse missing/wrong-type values to
   zero/empty/false. That collapse is fail-soft recovery, not a schema default
   table and not permission to invent silent struct field defaults.
3. Language-level automatic default injection into nominal structs during JSON
   decode is forbidden in this wave.
4. Callers that need distinguishable "missing" vs "present but zero" must use
   `hasObjectField` / `nodeType` before applying a default.

## Evidence fixtures

| Fixture | Expectation |
|---|---|
| `tests/misc/testJsonSchemaFieldPolicy.vj` | exit 0 — unknown keys preserved; null/missing/wrong-type defaults; required-field check shape |
| `tests/misc/testJsonValueExplicitAsCast.vj` | exit 0 — explicit narrowing (015.2) |
| `tests/misc/testJsonValueImplicitAssignForbidden.vj` | exit 1 — soft assign rejected |

## Non-goals

- JSON Schema / JSON Type Definition engine
- `std.config` module and product config fixtures (`VJLANG-LT-015.4`)
- TOML / YAML / INI
- Closed-struct codegen from schema documents
- Secret redaction (`VJLANG-LT-016.3`)

## Verification

```bash
python3 scripts/checks/language/check_vj_serialization_schema_policy_contract.py
./scripts/checks/language/check_vj_serialization_schema_policy_vm_native.sh
```
