# Stage12.3 Task 09: Worker Performance And Regression Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

Status: complete

## Objective

Prove the worker path improves real `vj run` and watch performance without
changing language or runtime semantics.

## Verification

- Focused worker pool tests
- Module scheduler tests
- Cache and relink tests
- `zig build test`
- `zig build`
- Representative `vj run` cold/warm measurements
- Representative `vj run --watch` leaf and API edit measurements

## Acceptance

- Independent modules show concurrent compilation.
- Serialized dependency chains remain correct and do not regress materially.
- VM/server remain alive during successful watch reload.
- No stale bytecode, duplicate global, initialization-order, or memory-lifetime
  regression is observed.

## Evidence

- Cold vjblog preparation covers 204 modules and 21 dependency levels.
- Warm preparation reports `reused=204, rebuilt=0`.
- Leaf watch edit keeps `/health` at HTTP 200 during background compilation and
  publishes one rebuilt module without stopping the server.
- Exported-API watch edit rebuilds the affected 30-module closure and keeps the
  VM/server alive.
- Logs expose planning, queue wait, worker execution, IR, bytecode, publish,
  and total generation wall time.
- `zig build`, `zig build test`, native pipeline, worker, scheduler, hot-reload,
  failed-generation, and API-closure checks pass.
