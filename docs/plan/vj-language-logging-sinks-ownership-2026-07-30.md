# VJ Logging Output Sinks and Resource Ownership

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-016.2`  
**Status:** Contract defined on top of `VJLANG-LT-016.1`. Redaction remains
`VJLANG-LT-016.3`; product examples and deterministic test output remain
`VJLANG-LT-016.4`–`016.5`.

## Scope

This contract locks which log sinks are admitted, who owns their OS resources,
and how flush/close/shutdown interact with `defer` and process exit. It does
not ship public `std.log` APIs, does not define secret redaction, and does not
make `print`/`println` into sinks.

## Sink inventory (baseline → future public mapping)

The C logging ABI already exposes handlers that a future `std.log` must map
honestly:

| Sink kind | C baseline | Public product role |
|---|---|---|
| Console | `vj_log_handler_console` | stdout and/or stderr text/structured lines |
| File | `vj_log_handler_file` | Append or truncate path-owned file |
| Rotating file | `vj_log_handler_rotating_file` | Size-bounded rotation; max file count |
| Callback | `vj_log_handler_callback` | In-process test/product bridge; not a network protocol |
| Null | `vj_log_handler_null` | Discard; useful for tests and `off`-like sinks |

Rejected as foundation sinks without a new owner task:

1. Network syslog / HTTP log shipping as a built-in sink
2. Shared memory or mmap ring buffers as the default product sink
3. Shelling out to `logger(1)` / `tee`
4. Treating Express `print(logLine)` as a language sink

## Ownership matrix

| Resource | Owner | Cleanup |
|---|---|---|
| `VjLogger` / future logger handle | Creator / registrant | Explicit `vj_logger_free` / future `close`; registry entries released by `vj_logger_shutdown` |
| Attached handlers | Owning logger after `add_handler` | Logger free/shutdown frees handlers it owns; do not double-free a handler still attached |
| File / rotating-file native `FILE*` | Handler | Handler free closes the file; flush before close when buffering |
| Console streams | Process stdio | Flush only; do not `fclose(stdout/stderr)` from logging cleanup |
| Formatter | Handler that holds it | Freed with handler unless explicitly detached by a future API |
| Callback `user_data` | Caller | Logging must not free caller-owned `user_data` unless the callback contract says so |

Rules:

1. Logging resources follow `VJLANG-FOUNDATION-008`: explicit close/flush, and
   `defer` is the deterministic cleanup primitive for product scopes.
2. GC finalizers must not be the only way file sinks close. Abandoned VM/native
   cleanup may later mirror db/socket abandoned handling, but that is an
   implementation task after `std.log` exists — not a promise of silent
   finalizer-based logging.
3. `vj_logger_flush` / future `flush` must be idempotent and safe to call from
   `defer` after successful emission.
4. `vj_logger_shutdown` is process-scoped teardown. Product code that still
   holds logger names after shutdown must fail closed on further emit (no use
   after free).
5. Adding the same handler instance to two loggers is forbidden unless a future
   shared-ownership API is explicitly defined. Baseline ownership is
   single-logger.
6. Path inputs for file sinks follow `std.path` / filesystem contracts
   (NUL rejection, no shell expansion). Relative paths are process-cwd relative
   and are not auto-rooted.

## Emit, flush, and failure

1. Emission is best-effort relative to the sink: a full disk or closed console
   must not convert into an uncaught VJ exception from inside a log call unless
   a future checked-log API opts in.
2. Sink write failures may drop the record or surface a counted/error metric
   later; they must not reopen soft `any → T` or swallow product `throw` stacks.
3. Formatters run before sink write. A formatter failure fails that record only.
4. Structured JSON formatting (`vj_log_formatter_json`) is an admitted text
   encoding of the 016.1 record shape; it is not a second schema language.

## Interaction with other I/O

| API | Relationship to logging sinks |
|---|---|
| `print` / `println` / `eprint` / `eprintln` | Independent text I/O; not registered sinks |
| `std.fs.write` / `append` | Whole-file APIs; not live log handles |
| `std.env` | May configure level/path strings; does not open sinks by itself |

## Non-goals

- Public `std.log` surface implementation (later 016 tasks / follow-on)
- Secret redaction (`VJLANG-LT-016.3`)
- Deterministic golden log capture for tests (`VJLANG-LT-016.5`)
- Async/batched remote shipping

## Verification

`scripts/checks/language/check_vj_logging_sinks_ownership_contract.py` verifies sink inventory,
ownership rules, flush/shutdown semantics, and rejected alternatives against
the C handler baseline.
