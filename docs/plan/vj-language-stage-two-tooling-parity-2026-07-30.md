# VJ Stage Two Naming, Editor, Formatter, Docs, and Parity

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-021.3`  
**Status:** Aggregate lane defined for Stage Two acceptance tooling/docs/parity.
Coverage/deferred matrix remains `VJLANG-LT-021.4`. Change record remains
`VJLANG-LT-021.5`.

## Scope

Verify Stage Two public surfaces stay camelCase-first, editor grammar-aligned,
formatter-clean on promoted fixtures, documented in the language reference, and
covered by VM/native parity evidence.

## Lanes

| Lane | Command / evidence |
|---|---|
| Naming | `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` |
| Editor | `python3 scripts/checks/language/check_vj_editor_grammar_contract.py` |
| Formatter | `$VJ_ARTIFACT_ROOT/bin/vjfmt --check` on Stage Two product fixtures listed below |
| Documentation | `python3 scripts/checks/stages/check_vj_stage_two_docs_contract.py` (language-reference Core Modules) |
| Serialization docs | `python3 scripts/checks/language/check_vj_serialization_config_docs_contract.py` |
| Parity | `python3 scripts/checks/language/check_vj_vm_native_parity.py` plus Stage Two product-user gate |

## Formatter fixture set

- `tests/misc/testFsProductFixtures.vj`
- `tests/misc/testProductConfigFixtures.vj`
- `tests/misc/testProductLoggingExamples.vj`
- `tests/misc/testCliCompilerToolFixture.vj`
- `tests/misc/testStageTwoPromotedCapabilityUsers.vj`
- `tests/parser/fixtures/task042FormatterRoundtrip.vj`

## Aggregate command

```bash
./scripts/checks/stages/check_vj_stage_two_tooling_parity.sh
```

## Explicit exclusions

1. Full Stage 11 whole-surface camelCase debt closure.
2. Shipping `std.args` / `std.log` (documented as not shipped).
3. Host `vj` release-bundle tooling inventory.

## Verification

`scripts/checks/stages/check_vj_stage_two_tooling_parity_contract.py` checks this document.
`scripts/checks/stages/check_vj_stage_two_tooling_parity.sh` runs the aggregate lane.
