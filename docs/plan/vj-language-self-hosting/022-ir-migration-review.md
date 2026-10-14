# VJ-BOOT-022 — IR and middle-end migration review

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Evaluate normal IR, Workflow IR lowering, and optimization-pass migration separately; keep the LLVM/native emitter and runtime ABI under stable ownership initially.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 022.1 | inventory IR/pass boundaries | ownership graph | version/identity listed |
| 022.2 | define serializable IR comparison | IR schema/report | deterministic digest |
| 022.3 | prototype one pass/lowering slice | shadow pass | positive/negative IR tests |
| 022.4 | measure compile/perf/codegen impact | benchmark report | claims bounded |
| 022.5 | decide ownership per pass | migration decision | rollback/fallback named |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | normal/Workflow IR contracts |
| E1 | prototype pass and serialized output |
| E2 | invalid lowering/policy/source-span negatives |
| E3 | VM/native behavior and artifact identity parity |
| E4 | workflow/release integration |
| E5 | pass-by-pass migration decision |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Contract | IR identity/version preserved | `planned` |
| Evidence | runtime/artifact parity | `planned` |
| Decision | no blanket rewrite claim | `planned` |
