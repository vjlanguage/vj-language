# VJ Serialization and Configuration Closure

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-015.5`  
**Status:** Closed for the LT-015 wave.

## Closure matrix

| Concern | Evidence |
|---|---|
| Boundaries | `docs/plan/vj-language-serialization-config-boundary-2026-07-30.md` |
| Explicit `JsonValue as T` | `tests/misc/testJsonValueExplicitAsCast.vj` + conversion contract |
| Soft assign diagnostic | `testJsonValueImplicitAssignForbidden.vj` → `Initializer type does not match declared type` |
| Schema/null/defaults policy | `tests/misc/testJsonSchemaFieldPolicy.vj` + schema policy contract |
| Product config fixtures | `tests/misc/testProductConfigFixtures.vj` |
| Formatter | `vjfmt --check` on `stdlib/std/jsonValue.vj` and LT-015 fixtures |
| Docs | `docs/reference/language-reference.md`, `docs/design/types.md` |

## Aggregate gate

```bash
./scripts/checks/language/check_vj_serialization_config_closure.sh
```

## Non-goals retained

- Public `std.config`
- JSON Schema engine
- First-class `Bytes`
- TOML/YAML/INI as language identity
