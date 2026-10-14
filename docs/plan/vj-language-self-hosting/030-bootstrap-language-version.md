# VJ-BOOT-030 — Bootstrap language version policy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Define the language and standard-library version that stage0 must support when
compiling bootstrap sources, including minimum-version rotation rules.

## Execution split

The policy is a Wave 0 contract. Version enforcement, compatibility fixtures,
and stage0 rotation verification are Wave 3 implementation work after the
bootstrap subset and standard-library slice exist.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 030.1 | define bootstrap language version | version contract | source annotations are explicit |
| 030.2 | define bootstrap stdlib API window | API matrix | stage0-compatible modules listed |
| 030.3 | define feature admission policy | review rule | new syntax cannot enter silently |
| 030.4 | define minimum stage0 rotation | release policy | upgrade requires evidence |
| 030.5 | define observable version enforcement | flag/manifest/feature-gate contract | active language and stdlib versions are reported |
| 030.6 | add compatibility corpus | old-stage fixtures | declared stage0 compiles sources |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | scope/owner policy plus bootstrap subset, stdlib, and release baselines |
| E1 | version policy and compatibility metadata |
| E2 | newer syntax, missing API, and old-stage negatives |
| E3 | stage0/stage1 source compilation comparison |
| E4 | release promotion checks minimum stage0 |
| E5 | version-rotation decision and migration notes |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Explicit | language and stdlib versions are named | `planned` |
| Compatible | released stage0 compiles bootstrap sources | `planned` |
| Governed | minimum-version changes require a decision | `planned` |
