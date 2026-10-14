# VJ-BOOT-018 — Stage3 and clean rebuild

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Verify the stage2 fixed point and a clean relocation outside the source checkout so self-hosting is not an accidental developer-machine path success.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 018.1 | build stage3 from stage2 | stage3 artifacts | fixed-point comparison |
| 018.2 | empty caches and control PATH | clean harness | hidden tools rejected |
| 018.3 | relocate archive | external build dir | no checkout access |
| 018.4 | test failure classification | failure report | missing inputs explicit |
| 018.5 | publish clean evidence | evidence bundle | target/revision recorded |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | stage2 and comparator contracts |
| E1 | clean/stage3 harness |
| E2 | absent cache/tool/source negative runs |
| E3 | stage2/stage3 and relocated parity |
| E4 | release candidate uses harness |
| E5 | fixed-point review and unresolved limits |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Fixed point | no unexplained semantic difference | `planned` |
| Relocation | external directory succeeds | `planned` |
| Purity | hidden dependency scan passes | `planned` |
