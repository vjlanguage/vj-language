# VJ Serialization and Configuration Boundary Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-015.1`  
**Status:** Boundary defined for JSON, text, binary, and configuration.
Explicit `JsonValue` conversion preservation, schema/error rules, product
fixtures, and VM/native/docs verification remain `VJLANG-LT-015.2`–
`VJLANG-LT-015.5`.

## Product problem

Server, game, tool, and native products need clear serialization boundaries
without:

- treating every dynamic bag as interchangeable `any` / `object` / `JsonValue`;
- inventing TOML/YAML/INI as language identity before a JSON/config owner
  exists;
- pretending binary payloads are first-class when the public surface still
  carries them as strings or base64 text;
- loading configuration through silent global mutation without an owned
  ingress path.

## Layer map

| Layer | Public owner | Carries | Does not carry |
|---|---|---|---|
| Text documents | `string`, `std.string`, `std.fs` read/write | UTF-8 text bytes as VJ strings | structured schema, binary integrity |
| JSON text API | `std.json` | parse/stringify/get/set over JSON *strings* and some `any` helpers | schema validation, config file discovery |
| JSON wire type | `std.jsonValue` (`JsonValue`, `JsonValueOrNull`) | recursive JSON-shaped values distinct from bare `any` | filesystem loading, env merging |
| Open dynamic bag | language `object` | mutable open fields; not a wire contract by itself | JSON null modeling, schema defaults |
| Environment config | `std.env` | process environment get/set strings | typed config structs, secret redaction |
| Binary payloads | `std.bytes` (VJLANG-STDLIB-LAYER-002.4) | first-class `Bytes` via `fromString`/`toBase64`/`toHex`/`alloc`/`slice`/`concat` | schema validation, config file discovery |

## JSON boundary

1. `std.json` owns document-oriented helpers: `parse`, `stringify`, `pretty`,
   `isValid`, path get/set, typed getters, and `parseValue` / `stringifyValue`
   for dynamic ingress/egress.
2. `parse` / invalid JSON collapse to empty string or `false` today; that
   collapse is a failure shape, not a valid empty document claim.
3. `std.jsonValue.JsonValue` is the library-owned JSON wire type from the
   foundation value-type boundary (`VJLANG-FOUNDATION-004`). It is not
   silently assignable to concrete scalars.
4. `std.jsonValue.fromAny` is the honest ingress from `any` into
   `JsonValueOrNull`. Non-JSON kinds become `null`.
5. Open `object` may hold JSON-shaped data but is not a substitute for
   `JsonValue` at typed product boundaries.
6. Explicit conversion to static types remains `VJLANG-LT-015.2`; schema
   errors, unknown fields, nullability, and defaults remain
   `VJLANG-LT-015.3`.

## Text boundary

1. VJ `string` is the public UTF-8 text carrier for source, filesystem, and
   most stdlib APIs.
2. `std.fs.read` / `write` / `append` move whole-file text. They are not a
   configuration loader and do not parse JSON/TOML.
3. Text normalization, encoding labels beyond UTF-8, and newline policy are not
   redefined here; filesystem contracts own path and IOError shapes.
4. Printing/logging text sinks are owned by later logging tasks
   (`VJLANG-LT-016`), not by serialization.

## Binary boundary

1. Binary payloads are now owned by `std.bytes`
   (`VJLANG-STDLIB-LAYER-002.4`), shipped with VM + native parity.
2. `std.bytes` provides `fromString`, `fromBase64`, `fromHex`, `alloc`,
   `len`, `get`, `set`, `slice`, `concat`, `equals`, `toString`, `toBase64`,
   `toHex`, and `isBytes`.
3. Binary data crosses boundaries as explicit `Bytes` objects, not hidden
   inside `string` values.
4. Inventing a second silent binary type behind `string` remains rejected.
5. `std.bytes` does not redefine JSON or config identity.

## Configuration boundary

1. Configuration ingress is composed, not a single language built-in:
   - environment: `std.env.get` / `set`;
   - files: `std.fs.read` of a chosen path;
   - structured decode: `std.json` / `JsonValue` (and later schema owners).
2. There is no public `std.config` module in this wave. Products must not be
   taught that a framework or retired product owns process configuration.
3. Configuration must not auto-exec shell fragments or remote URLs as the
   default load path.
4. Secret-bearing configuration redaction is owned with logging/diagnostics
   (`VJLANG-LT-016.3`), not by inventing a second env API here.
5. Product-shaped configuration fixtures remain `VJLANG-LT-015.4`.

## Rejected alternatives

1. Making `any` the public JSON wire type.
2. Silent `JsonValue` → concrete scalar assignment.
3. Declaring TOML/YAML/INI support without an implementation owner.
4. Treating base64 strings as a hidden `Bytes` type.
5. Auto-loading `config.json` from CWD on process start.
6. Shelling out to `jq` / `envsubst` as the serialization foundation.

## Evidence anchors

- `stdlib/std/json.vj`, `stdlib/std/jsonValue.vj`, `stdlib/std/env.vj`
- `docs/plan/vj-language-value-type-boundary-2026-07-29.json`
- `docs/plan/vj-language-dynamic-boundary-tax-2026-07-29.json`
- Fixtures: `tests/misc/testJsonValueModuleContract.vj`,
  `tests/misc/testJsonValueOrNullQuestionForm.vj`

## Relationship to adjacent owners

- Explicit JsonValue conversion: `VJLANG-LT-015.2`
- Schema errors / unknown fields / defaults: `VJLANG-LT-015.3`
- Product configuration fixtures: `VJLANG-LT-015.4`
- VM/native/docs verification: `VJLANG-LT-015.5`
- Value-type boundary: `VJLANG-FOUNDATION-004`
- Dynamic boundary tax: `VJLANG-FOUNDATION-005`
- Database boundary (completed): `VJLANG-LT-014`

## Verification

`scripts/checks/language/check_vj_serialization_config_boundary_contract.py` verifies that
JSON/text/binary/configuration layers and rejected alternatives are recorded.
