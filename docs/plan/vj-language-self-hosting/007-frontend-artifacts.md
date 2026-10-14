# VJ-BOOT-007 — Canonical frontend artifacts

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Define canonical comparison artifacts for tokens, AST summaries, diagnostics, symbol/type summaries, and formatted source.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 007.1 | inventory AST/diagnostic fields | field matrix | spans/identity included |
| 007.2 | define canonical serialization | versioned schema | deterministic ordering |
| 007.3 | implement C++ emitter | artifact command | full corpus emits |
| 007.4 | add normalization rules | comparison config | paths normalized only |
| 007.5 | add golden artifacts | checked-in fixtures | intentional changes reviewed |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | AST/grammar/diagnostic authority references |
| E1 | schema and emitter |
| E2 | malformed/unsupported construct artifacts |
| E3 | repeated output deterministic |
| E4 | shadow frontend consumes artifacts |
| E5 | schema version and golden policy documented |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Complete | relevant identity/spans represented | `planned` |
| Deterministic | same input gives same normalized artifact | `planned` |
