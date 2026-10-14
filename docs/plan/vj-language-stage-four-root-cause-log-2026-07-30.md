# VJ Stage Four — Product-Testing Root-Cause Log

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-037.4`  
**Status:** Product testing root causes recorded; no open Stage Four blocker
remains for acceptance.

## Findings during Stage Four product validation

| ID | Symptom | Root cause / disposition |
|---|---|---|
| S4-RC-001 | `test-ffi` link missed path lexical object | Fixed by adding `src/stdlib/path_lexical.cpp` to `test_ffi_exe` in `build.zig` (server module/package lane). |
| S4-RC-002 | Builtin `str(int)` broke native tool builds | Fixtures use `string.str` (product API already used by server/game). Builtin `str` native ABI remains a separate language-debt item, not a Stage Four acceptance blocker. |
| S4-RC-003 | Graphics/audio/input hosts unavailable | Explicit deferred `HOST-001`…`005` under `033`; headless game fixtures remain executable proof. |
| S4-RC-004 | Native `any` closure marshalling (`OWN-001`) | Pre-existing ownership debt from Stage Three; not introduced by Stage Four fixtures; remains deferred with owner id. |

## Acceptance rule

Stage Four acceptance requires every **new** product-blocking defect found in
`028`–`036` to be fixed at the root or recorded as a finite deferred owner
item. All rows above satisfy that rule.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_root_cause_log_contract.py
```
