# VJ-BOOT-017 — Differential and fixed-point gates

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Converge differences among the C++ production compiler, stage0, stage1, and stage2 into an explainable and versioned comparison system.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 017.1 | compare tokens/AST/spans | frontend report | no unexplained mismatch |
| 017.2 | compare diagnostics/symbols/types | semantic report | normalized only |
| 017.3 | compare normal and Workflow IR | IR report | digest/roles/policies match |
| 017.4 | compare formatter/manifests | artifact report | deterministic output |
| 017.5 | add intentional-difference ledger | reviewed exceptions | every exception has owner |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | canonical artifact schemas |
| E1 | comparator and normalization config |
| E2 | injected mismatch fixtures detected |
| E3 | stage matrix across supported platforms |
| E4 | comparator is bootstrap/release gate |
| E5 | exception ledger and closure review |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Detection | real mismatch fails gate | `planned` |
| Explanation | allowed noise explicit | `planned` |
| Coverage | compiler and Workflow IR included | `planned` |
