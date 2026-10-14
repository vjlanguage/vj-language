# Stage12.2 Task 08: Extract Single-Module Bytecode Compile

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Extract one reusable compile entrypoint that emits bytecode for exactly one canonical module path without rebuilding unrelated modules.

## Deliverable

- one callable single-module bytecode compilation path owned by the run pipeline

## Verification

- one focused test or command proving a selected module compiles to bytecode without forcing a whole-entry rebuild path

## Evidence

```text
$VJ_ARTIFACT_ROOT/bin/vj run --emit-module-bytecode vjblog/app.vj vjblog/app.vj /tmp/vjblog-app-local.vjbc
  Module bytecode generated for .../vjblog/app.vj (..., 466.37ms)
  23,448 bytes, 5 functions
```

The same entry previously emitted a folded import graph with 2,789 functions.

## Out Of Scope

- entry relink from multiple module artifacts
