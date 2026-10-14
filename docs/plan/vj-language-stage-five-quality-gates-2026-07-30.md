# VJ Stage Five — Continuous Quality Gates

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner tasks:** `VJLANG-LT-044.1` … `VJLANG-LT-044.5`  
**Status:** Continuous quality gate bundle locked for Stage Five foundation.

## 044.1 Syntax, editor, type, collection, module, package, FFI
(`VJLANG-LT-044.1`)

| Gate | Command |
|---|---|
| Language foundation contract | `python3 scripts/checks/language/check_vj_language_foundation_contract.py` |
| Syntax inventory | `python3 scripts/checks/language/check_vj_syntax_inventory.py` |
| Module/package/FFI boundary | `zig build test-module` / `zig build test-package` / `zig build test-ffi` (via aggregate) |

## 044.2 VM/native parity and product fixtures
(`VJLANG-LT-044.2`)

| Gate | Command |
|---|---|
| Stage Four acceptance | `make check-vj-stage-four-acceptance` |
| Stage Five CLI inventory | `make check-vj-stage-five-cli-inventory` |
| Compatibility fixture | `make check-vj-stage-five-compatibility-migration` |

## 044.3 Performance, GC observations, release staging
(`VJLANG-LT-044.3`)

| Gate | Command |
|---|---|
| Product perf gate | `make check-vj-product-perf-gate` |
| Runtime observability / Stage Three evidence | `python3 scripts/checks/language/check_vj_runtime_observability_reference_contract.py` |
| Clean install staging | `make check-vj-stage-five-clean-install` |

## 044.4 Immutable commands, artifacts, and results
(`VJLANG-LT-044.4`)

The aggregate script `scripts/checks/stages/check_vj_stage_five_quality_gates.sh` prints each
command before execution and fails closed on the first non-zero exit. Evidence
artifacts for clean-install remain in
`docs/plan/vj-language-stage-five-clean-install-evidence-2026-07-30.md`.

## 044.5 Fail closed when evidence is missing or stale
(`VJLANG-LT-044.5`)

- Missing scripts, fixtures, or contract docs → gate failure
- Skipped product lanes → gate failure
- Unavailable multi-target release claims without host evidence → forbidden
  (see clean-install `039.5`)

## Entry point

```text
make check-vj-stage-five-quality-gates
```

## Forbidden

1. Marking Stage Five quality green while any listed gate fails.
2. Softening fail-closed behavior for missing evidence.
