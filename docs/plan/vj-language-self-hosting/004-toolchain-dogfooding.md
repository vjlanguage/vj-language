# VJ-BOOT-004 — Toolchain dogfooding

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Use the existing production `vj` to run VJ-owned tools first. This introduces VJ into its own engineering workflow without making those tools bootstrap-root dependencies.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 004.1 | choose bounded tools | tool ownership list | each has fallback |
| 004.2 | implement inventory/fixture tool | VJ source and CLI | positive/negative CLI tests |
| 004.3 | implement benchmark/evidence collector | normalized report | repeated comparison |
| 004.4 | integrate non-blocking release use | workflow invocation | failure leaves fallback |
| 004.5 | document contributor path | command guide | clean user can run tools |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | selected scope and fallback owners |
| E1 | VJ source, fixtures, command entrypoints |
| E2 | malformed input, missing file, command failure cases |
| E3 | VM/native run parity where applicable |
| E4 | real release/verification workflow consumes output |
| E5 | tool inventory and limitations updated |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Useful | real VJ-maintenance workflow uses it | `planned` |
| Safe | fallback remains available | `planned` |
| Portable | macOS/Linux clean run | `planned` |
