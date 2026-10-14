# VJ-BOOT-013 — Compile shadow frontend with current VJ

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Compile and run the VJ lexer, parser, AST, formatter, and comparison tools as ordinary VJ source using the current C++ `vj` compiler.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 013.1 | define VJ source ownership | source tree map | no private C++ include |
| 013.2 | compile frontend modules | binaries/modules | current `vj` build |
| 013.3 | run full differential corpus | reports | unexplained mismatch zero |
| 013.4 | run VM/native frontend tools | parity report | results/errors match |
| 013.5 | package bootstrap candidate | staged layout | relocation run |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | subset, stdlib, artifact contracts |
| E1 | VJ source and build registration |
| E2 | frontend malformed-source cases |
| E3 | C++/VJ plus VM/native differential |
| E4 | clean package run |
| E5 | source ownership and fallback recorded |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Compiled | current production `vj` builds it | `planned` |
| Independent | no private C++ dependency | `planned` |
| Comparable | canonical artifacts match | `planned` |
