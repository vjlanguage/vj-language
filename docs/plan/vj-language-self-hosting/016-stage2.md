# VJ-BOOT-016 — Build stage2

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Use stage1 to rebuild the same VJ compiler sources and produce the first releasable candidate compiled by the current VJ compiler.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 016.1 | invoke stage1 with explicit identity | stage2 build log | no stage0 substitution |
| 016.2 | rebuild VJ-owned components | stage2 binaries | provenance recorded |
| 016.3 | link/test runtime contracts | stage2 toolchain | ABI/runtime parity |
| 016.4 | run user-facing compiler matrix | stage2 results | language/workflow/tool gates |
| 016.5 | package candidate | stage2 archive | release metadata complete |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | stage1 artifact and source revision |
| E1 | stage2 invocation and input manifest |
| E2 | forced stage0 fallback negative |
| E3 | production/stage1/stage2 parity |
| E4 | release candidate clean install |
| E5 | stage2 promotion decision |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Self-rebuild | VJ-owned source built by stage1 | `planned` |
| User-ready | accepted compiler matrix passes | `planned` |
| Promotion-safe | fallback and rollback retained | `planned` |
