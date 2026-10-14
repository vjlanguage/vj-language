# VJ-BOOT-009 — VJ shadow parser and AST

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Implement the parser and AST builder in VJ while preserving source spans, clone/compare behavior, and the boundary between ordinary language and native Workflow syntax.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 009.1 | implement declarations/expressions | parser module | positive corpus |
| 009.2 | implement types/generics/imports | AST fields | type-shape parity |
| 009.3 | implement workflow declarations/controls | workflow AST | native grammar parity |
| 009.4 | implement recovery/diagnostics | source errors | negative corpus |
| 009.5 | implement clone/compare/serialization | AST artifact | structural equality |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | formal grammar and AST contract |
| E1 | VJ parser/AST sources |
| E2 | missing branch, bad type, invalid nesting negatives |
| E3 | C++/VJ AST and span differential |
| E4 | formatter/LSP/shadow integration |
| E5 | grammar contract and fixture inventory updated |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Shape parity | canonical AST fields match | `planned` |
| Workflow parity | Activity/control identity preserved | `planned` |
| Recovery | diagnostics and spans match | `planned` |
