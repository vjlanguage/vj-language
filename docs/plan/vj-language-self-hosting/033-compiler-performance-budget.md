# VJ-BOOT-033 — Compiler performance and resource budgets

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Define compiler build-time, throughput, memory, incremental, formatter, LSP,
and stage1/stage2 resource budgets against the C++ production baseline.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 033.1 | collect C++ baseline | benchmark report | repeated measurements stable |
| 033.2 | define project-size fixtures | small/full/release corpus | fixture inputs pinned |
| 033.3 | measure stage1/stage2 deltas | stage report | wall/RSS/throughput recorded |
| 033.4 | define formatter/LSP budgets | tooling budget | latency/memory gates |
| 033.5 | pin benchmark protocol | benchmark environment contract | revision, host, target, cache mode, corpus, timeout, and RSS method are explicit |
| 033.6 | define provisional thresholds | budget decision record | stage1 <= 2.0x C++ time, stage2 <= 1.5x stage1, RSS <= 2.0x C++ baseline unless revised by evidence |
| 033.7 | integrate promotion threshold | performance gate | budget violation blocks promotion |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | compiler ownership and supported-target baselines |
| E1 | benchmark harness, fixtures, and budget schema |
| E2 | malformed source, large input, timeout, and memory cases |
| E3 | C++/stage1/stage2 and VM/native measurements |
| E4 | release workflow records performance results |
| E5 | budget decision, exceptions, and rollback policy |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Measured | repeatable baseline and stage deltas | `planned` |
| Useful | compiler remains operationally acceptable | `planned` |
| Governed | budget violations require explicit decision | `planned` |
