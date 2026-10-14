# VJ-BOOT-015 — Build stage1

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Use stage0 to compile the VJ compiler sources and produce stage1. VJ-owned components must not be silently compiled by a production binary from the source tree.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 015.1 | define stage0 invocation | bootstrap command | compiler identity logged |
| 015.2 | compile VJ-owned frontend/tools | stage1 artifacts | source list complete |
| 015.3 | link declared C++ backend/runtime | stage1 toolchain | ABI versions match |
| 015.4 | run subset/full frontend tests | stage1 reports | expected parity |
| 015.5 | package stage1 evidence | stage manifest | reproducible inputs |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | stage0 and source revision fixed |
| E1 | stage build driver and labels |
| E2 | forced wrong compiler/path negative |
| E3 | stage1 vs production frontend/VM/native parity |
| E4 | stage1 feeds stage2 task |
| E5 | stage1 manifest and logs archived |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Correct compiler | only declared stage0 used | `planned` |
| Functional | accepted matrix passes | `planned` |
| Auditable | stage inputs recorded | `planned` |
