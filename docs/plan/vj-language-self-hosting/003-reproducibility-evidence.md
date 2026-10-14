# VJ-BOOT-003 — Bootstrap metrics and reproducibility

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Establish auditable stage-build evidence; a zero exit code alone does not constitute bootstrap completion.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 003.1 | record command/environment/tool identities | build evidence schema | every run attributable |
| 003.2 | record generated files and cache state | artifact inventory | cache cannot hide inputs |
| 003.3 | normalize paths/timestamps/linker noise | comparison rules | false differences classified |
| 003.4 | produce evidence bundle | machine-readable bundle | clean replay reads bundle |
| 003.5 | define mismatch taxonomy | semantic/build/environment classes | triage fixtures pass |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | reproducibility and supported-target contract |
| E1 | recorder/comparator scripts and schemas |
| E2 | intentional source/tool/environment mismatch fixtures |
| E3 | two clean runs with classified comparison |
| E4 | bundle consumed by bootstrap/release gate |
| E5 | evidence index records observations, not expectations |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Traceability | all inputs/tools recorded | `planned` |
| Classification | semantic vs noise mismatch separated | `planned` |
| Replay | bundle can be inspected independently | `planned` |
