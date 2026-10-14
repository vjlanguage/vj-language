# VJ-BOOT-005 — Workflow release orchestration

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Use native Workflow to express VJ build, test, verification, packaging, and release while retaining a runnable stage0 fallback and avoiding circular dependencies.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 005.1 | define release Activity contracts | typed build/test/publish schemas | unknown Activity rejected |
| 005.2 | model platform matrix | workflow source | branch identity preserved |
| 005.3 | model retries/timeouts/artifacts | IR/release policy | retry only declared effects |
| 005.4 | retain minimal stage0 entrypoint | fallback script | runs without new compiler |
| 005.5 | execute release fixture | release evidence | archive/hash/signature checks pass |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | workflow G0-G2 and release boundary accepted |
| E1 | canonical workflow source and Activity schemas |
| E2 | failed build, timeout, retry, missing artifact negatives |
| E3 | VM/native result and failure identity parity |
| E4 | real release manifest and platform artifacts |
| E5 | bootstrap non-circularity review |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Orchestration | release workflow runs end-to-end | `planned` |
| Recovery | declared retry/timeout behavior observed | `planned` |
| Non-circular | stage0 fallback runs independently | `planned` |
