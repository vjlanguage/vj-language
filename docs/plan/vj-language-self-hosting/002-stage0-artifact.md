# VJ-BOOT-002 — Stage0 artifact contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Define the relocatable stage0 archive, version identity, target platforms, ABI, and dependency closure used by later stages.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 002.1 | inventory binary, stdlib, native libs, metadata | archive manifest | all runtime inputs listed |
| 002.2 | define identity fields | stage0 metadata schema | revision/target/ABI/stage present |
| 002.3 | define install layout | relocation contract | no source-tree path required |
| 002.4 | implement archive inspection | inspector command | valid/invalid archives classified |
| 002.5 | run clean stage0 compile | fixture artifact | clean directory succeeds |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | supported targets and ABI versions |
| E1 | archive builder, manifest, inspector |
| E2 | missing file, wrong target, stale ABI negatives |
| E3 | macOS/Linux relocated compile comparison |
| E4 | stage0 used by a later bootstrap fixture |
| E5 | archive hash and evidence bundle recorded |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Complete contents | manifest matches loaded inputs | `planned` |
| Relocatable | build outside source tree | `planned` |
| Fail closed | invalid inputs rejected | `planned` |
| Reproducible | metadata and hashes recorded | `planned` |
