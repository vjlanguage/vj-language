# VJ Stage Two Standard-Library Contract Lane

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-021.1`  
**Status:** Aggregate lane defined and executed for Stage Two owners
`VJLANG-LT-011`–`020`. Product-user verification remains `021.2`. Naming/
editor/formatter/parity remain `021.3`. Coverage matrix remains `021.4`.
Change record remains `021.5`.

## Scope

Run every machine-checked **contract / inventory** gate owned by Stage Two
public standard-library productization. This lane does **not** re-run full
VM/native fixture matrices (those remain under their domain owners and
`021.2`/`021.3`).

## Aggregate command

```bash
python3 scripts/checks/stages/check_vj_stage_two_stdlib_contracts.py
```

## Coverage by owner

| Owner | Checkers included |
|---|---|
| 011 fs/path | path inventory, path semantics, fs API, fs error ownership, fs cleanup/platform |
| 012 process | handle ownership, stdio/exit, timeout/signal/env, shell rejection |
| 013 network | types, timeout/close, resource/task, HTTP library boundary |
| 014 database | driver inventory, ownership, binding, migration, abandoned cleanup |
| 015 serialization | boundary, JsonValue conversion, schema, product config, docs |
| 016 logging | levels/fields, sinks, redaction, product examples |
| 017 time/rand/id | wall/mono, timezone/format, randomness, identifier serialization |
| 018 collections | iteration audit, missing ops, semantics |
| 019 resources | inventory, defer, GC/abandoned, diagnostics, verification matrix |
| 020 CLI | argv/help, subcommand/env/config, exit codes, completion/diagnostics |

Exact script paths are the ordered tuple in
`scripts/checks/stages/check_vj_stage_two_stdlib_contracts.py`.

## Explicit exclusions

1. Stage One grammar/editor/`FOUNDATION-001..016` gates (already closed).
2. Heavy VM/native product fixture aggregates (owned by domain `*.sh` gates and
   later `021.2`).
3. Host `vj` CLI release inventory (release owners).

## Verification

`python3 scripts/checks/stages/check_vj_stage_two_stdlib_contracts.py` must exit 0 and report
the full checker count.
