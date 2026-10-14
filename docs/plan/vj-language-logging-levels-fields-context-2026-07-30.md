# VJ Logging Levels, Fields, Contexts, and Error Correlation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-016.1`  
**Status:** Contract defined. Output sinks/resource ownership remain
`VJLANG-LT-016.2`; redaction remains `VJLANG-LT-016.3`; product examples and
deterministic test output remain `VJLANG-LT-016.4`–`016.5`.

## Scope

This contract locks the product meaning of log levels, structured fields,
logger/call contexts, and correlation with VJ errors. It does not ship a
public `std.log` module yet, does not redefine `print`/`println`/`eprint` as
structured logging, and does not choose sink ownership or secret redaction.

## Current baseline (honest inventory)

| Surface | Status |
|---|---|
| C ABI `include/vj/logging.hpp` / `src/stdlib/logging.cpp` | Exists with `VjLogLevel` TRACE..OFF, named loggers, handlers, formatters |
| Public VJ module `std.log` | Not shipped |
| Global I/O `print` / `println` / `eprint` / `eprintln` | Text I/O only; not structured records |
| Express access/error `print(logLine)` | Product-local text lines; not the language logging contract |

The future public VJ logging surface must align with this contract rather than
inventing a second level ladder or silent field schema.

## Levels

Canonical ordered levels (low → high severity), matching `VjLogLevel`:

| Name | Value | Product meaning |
|---|---|---|
| `trace` | 0 | Finest execution tracing |
| `debug` | 1 | Developer diagnostics |
| `info` | 2 | Routine operational events |
| `warn` | 3 | Recoverable or unexpected conditions |
| `error` | 4 | Failure that needs operator attention |
| `fatal` | 5 | Process-threatening failure |
| `off` | 6 | Disable emission (threshold only; not a record level) |

Rules:

1. A logger or sink emits a record only when `record.level >= configuredLevel`
   and `configuredLevel != off` (with `off` meaning no emission).
2. Level names in public VJ APIs must be camelCase identifiers or string
   constants that map 1:1 to the table above (`trace`…`fatal`), not a parallel
   ladder (`verbose`, `critical`, syslog-only names) without an owner task.
3. Throwing an error does not automatically emit a log record. Correlation is
   explicit (see below).

## Fields

A structured log record carries at least:

| Field | Required | Type intent | Notes |
|---|---|---|---|
| `level` | yes | level enum/name | From the table above |
| `message` | yes | string | Human-readable event summary |
| `logger` | yes | string | Logger name; empty/`"root"` for the default |
| `timestamp` | yes | time/instant carrier | Sink formats; clock source is sink-owned |
| `fields` | no | open `object` / JSON-shaped bag | Additional structured key/values |
| `file` / `line` / `function` | no | source location | Optional; must not be required for emission |
| `threadId` / task id | no | runtime identity | Optional; task correlation uses explicit fields |

Rules:

1. `message` is text. Structured data belongs in `fields`, not by parsing
   free-form printf into columns.
2. Unknown keys inside `fields` are preserved (open bag), consistent with the
   JSON unknown-field policy (`VJLANG-LT-015.3`).
3. Soft coercion of `fields` values into concrete static types follows the
   JsonValue/`as T` boundary; logging must not reopen implicit `any → T`.
4. There is no required OpenTelemetry/`traceparent` wire format in this wave;
   correlation ids are ordinary string fields until a later owner task.

## Contexts

Two context layers are admitted:

1. **Logger context** — key/value bag attached to a named logger for the
   logger's lifetime (service name, process role, build id).
2. **Call / scope context** — key/value bag merged into a single emission
   (request id, user id, operation name). Scope context overrides logger
   context on key collision for that record only.

Rules:

1. Context merge is shallow key overlay into `fields` (or an equivalent
   structured section). Nested deep-merge is not required.
2. Context values must be JSON-shaped (`JsonValue` / scalars / object /
   arrays). Opaque native pointers are not public field values.
3. Clearing or replacing scope context is explicit. GC finalizers must not be
   the context cleanup mechanism (`VJLANG-FOUNDATION-008`).
4. Child tasks do not inherit mutable logger context by shared mutable alias
   unless the product copies fields into the child explicitly.

## Error correlation

| Failure style | Logging correlation rule |
|---|---|
| `throw` / `catch` | Catch sites may log at `error`/`warn` with `fields.error` / `fields.errorType` and an optional `correlationId`; throw itself does not log |
| Returned ordinary error values | Caller logs when the failure is observable at a product boundary |
| Task rejection (`std.task`) | Wait/catch sites own logging; include `fields.taskId` when available |
| IOError / filesystem checked errors | Prefer stable `domain` / `code` / `operation` fields from the error payload |
| Fatal process abort (`panic`) | May emit at most one `fatal` record before abort; not a structured sink guarantee in this wave |

Stable correlation field names when present:

- `correlationId` — end-to-end request/operation id
- `causeMessage` — string form of a caught/returned error message
- `errorDomain` / `errorCode` / `errorOperation` — structured error identity

Products must not invent a second parallel id namespace (`request_id` vs
`correlationId`) in first-party std surfaces; Express may keep historical
`requestId` until an Express-owned rename task.

## Rejected alternatives

1. Treating `println` as the structured logging API.
2. Auto-logging every thrown value at the language runtime.
3. Shipping OpenTelemetry as a hard dependency of `std.log`.
4. Requiring source location on every record.
5. Silent secret redaction without `VJLANG-LT-016.3`.

## Relationship to adjacent owners

- Sinks and ownership: `VJLANG-LT-016.2`
- Redaction/secrets: `VJLANG-LT-016.3`
- Product examples: `VJLANG-LT-016.4`
- Deterministic test output: `VJLANG-LT-016.5`
- Error/resource policy: `VJLANG-FOUNDATION-008`
- Serialization fields shape: `VJLANG-LT-015.3`

## Verification

`scripts/checks/language/check_vj_logging_levels_fields_context_contract.py` verifies that
levels, fields, contexts, correlation names, and rejected alternatives are
recorded against the C `VjLogLevel` baseline.
