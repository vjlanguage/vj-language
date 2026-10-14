# VJ-BOOT-020 — Frontend ownership migration

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

After differential results remain stable for at least one complete release cycle, promote the VJ lexer/parser/AST frontend to production ownership while retaining the C++ differential fallback.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 020.1 | define promotion slice | frontend boundary | no semantic drift hidden |
| 020.2 | switch compiler consumers | build/LSP/formatter links | all use VJ frontend |
| 020.3 | retain C++ differential path | comparison mode | production failure diagnosable |
| 020.4 | run grammar/workflow corpus | parity reports | spans/diagnostics/control identity |
| 020.5 | release and rollback | promotion evidence | revert path tested |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | 017/018 stable and promotion review |
| E1 | consumer ownership changes |
| E2 | parser recovery/generic/import/workflow negatives |
| E3 | C++/VJ frontend and downstream parity |
| E4 | clean release with VJ frontend |
| E5 | promotion and emergency fallback record |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Production | compiler/tooling consume VJ frontend | `planned` |
| Compatibility | public grammar/diagnostics preserved | `planned` |
| Rollback | C++ path remains runnable | `planned` |
