# VJ-BOOT-032 — Stage command semantics

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Freeze stable command and output semantics for fast stage1 development,
stage2 release builds, stage3 verification, clean relocation, and diagnostics.

## Execution split

The command/profile policy is frozen in Wave 0. Driver integration, fail-closed
implementation, and compatibility execution are Wave 2 work after the
bootstrap driver contract exists.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 032.1 | define command profiles | command matrix | each command has one stage meaning |
| 032.2 | define compiler identity output | version schema | stage/source/ABI shown |
| 032.3 | separate fast and release paths | build entrypoints | stage1 cannot satisfy release |
| 032.4 | define misuse and missing-input errors | diagnostics contract | fail-closed negatives |
| 032.5 | add command compatibility tests | CLI corpus | documented commands remain stable |
| 032.6 | publish stage/profile matrix | command authority table | development, release, verify, and clean commands cannot be conflated |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | component matrix and bootstrap driver contract |
| E1 | command/config/version implementation |
| E2 | stage confusion, missing input, and wrong target negatives |
| E3 | fast/release/verify/clean command comparison |
| E4 | contributor and release workflows use intended profiles |
| E5 | command semantics and compatibility policy documented |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Unambiguous | each command maps to one stage profile | `planned` |
| Safe | release cannot pass with stage1 only | `planned` |
| Inspectable | compiler identity appears in output/artifacts | `planned` |
