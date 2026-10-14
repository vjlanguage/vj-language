# VJ Stage Four — Game Runtime Non-Guarantees

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-032.5`  
**Status:** Documents what Stage Four game fixtures do **not** make a
core-language guarantee. Completes `VJLANG-LT-032`.

## Not guaranteed by core VJ / these fixtures

1. hard-real-time or soft-real-time frame budgets.
2. Stable FPS, vsync, or GPU/audio latency.
3. A graphics, windowing, or input-device host ABI (owned later by `033`).
4. Per-frame `gc_collect` / incremental control from `std.gc` (diagnostics only).
5. Background OS threads executing VJ callables.
6. Portability of observed heap/pause numbers across hosts (`026.5`).

## What is guaranteed by the fixtures

1. Deterministic headless frame/state evolution under owner-pumped tasks.
2. Explicit task close at shutdown.
3. VM/native parity for the printed `STAGE4_GAME*` observable lines.
4. Honest refusal of hard-RT / graphics claims.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_game_non_guarantees_contract.py
./scripts/checks/stages/check_vj_stage_four_game_runtime_boundaries_vm_native.sh
```
