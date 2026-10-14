# VJ-BOOT-010 — Shadow formatter and LSP consumers

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Use VJ frontend artifacts to drive shadow formatter and LSP consumers, validating the editor contract without changing the production parser owner.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 010.1 | implement formatter consumer | VJ formatter path | round-trip corpus |
| 010.2 | implement diagnostic consumer | LSP diagnostic adapter | positive/negative cases |
| 010.3 | support overlays/imports | workspace fixture | overlay wins over disk |
| 010.4 | compare navigation/symbols | LSP differential report | symbols/spans match |
| 010.5 | run resource limits | bounded process | OOM/timeout fail closed |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | native LSP GA contract |
| E1 | shadow formatter/LSP source |
| E2 | invalid syntax, missing import, overlay negatives |
| E3 | C++/VJ diagnostic/navigation comparison |
| E4 | focused corpus on macOS/Linux |
| E5 | shadow-only status and promotion criteria |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Format | round-trip stable | `planned` |
| Diagnostics | source-backed and span-correct | `planned` |
| Workspace | overlay/import behavior matches | `planned` |
