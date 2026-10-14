# VJ Language Foundation Stage Two Acceptance

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Scope:** `VJLANG-LT-011` through `VJLANG-LT-021`  
**Acceptance owner:** VJ Language Foundation long-term task list  
**Owner task:** `VJLANG-LT-021.5`

## Result

Stage Two is accepted for public standard-library productization of the covered
surfaces in
[`docs/plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md`](../plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md).

Server, game, and compiler-tool product classes can use the promoted public
`std.*` modules with no private duplicate libraries for those capabilities.
Web is not the design center. Unshipped modules (`std.log`, `std.args`) and
other deferred rows remain explicitly deferred.

## Evidence commands

The following commands passed on the current macOS ARM64 development host:

```text
python3 scripts/checks/stages/check_vj_stage_two_stdlib_contracts.py
./scripts/checks/stages/check_vj_stage_two_product_users_vm_native.sh
./scripts/checks/stages/check_vj_stage_two_tooling_parity.sh
python3 scripts/checks/stages/check_vj_stage_two_coverage_deferred_matrix_contract.py
```

Observed focused results:

- Stage Two stdlib contracts: `43/43` checkers passed;
- three-product-users aggregate passed (foundation S/G/T, fs/config/logging/
  collections/CLI product fixtures, plus
  `testStageTwoPromotedCapabilityUsers.vj` on VM and native);
- naming/editor/formatter/docs/parity lane passed (launch-stdlib camelCase
  `new_violations=0`, editor grammar green, `vjfmt --check` on Stage Two
  fixtures, language-reference Core Modules updated, VM/native parity green);
- coverage/deferred matrix contract passed.

## Public documentation

- Language reference Core Modules list Stage Two stdlib owners (`std.path`,
  `std.fs`, `std.process`, `std.socket`, `std.db`, `std.collections`,
  `std.task`, …) and honestly mark `std.log` / `std.args` as not shipped:
  [`docs/reference/language-reference.md`](../reference/language-reference.md).
- Task API remains
  [`docs/reference/vj-task-api.md`](../reference/vj-task-api.md).
- Coverage versus deferred capabilities:
  [`docs/plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md`](../plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md).

## Deferred scope (not Stage Two acceptance)

Recorded in the coverage matrix, including but not limited to:

- public `std.log` and `std.args` implementations (later shipped under
  `VJLANG-STDLIB-LAYER-002`);
- public `std.fs` open file/directory handles and `resolveWithin` (later
  shipped under `VJLANG-STDLIB-LAYER-002`);
- PostgreSQL/MySQL drivers as **ecosystem / L4** behind Driver SPI (not
  language TODOs; SPI + public `DbPool`/`DbStatement` shipped under
  `VJLANG-STDLIB-LAYER-003`);
- `std.config` / TOML/YAML/INI identity;
- IANA tzdb; Fish/PowerShell completion; deep CLI subcommand trees;
- `async`/`await`, channels, actors, and generic `Task<T>` syntax.

These remain future owner tasks, not hidden acceptance assumptions.

## Stage exit goal check

> VJ has a coherent standard library for real products, without duplicating
> language concepts for each domain.

Satisfied for the covered Stage Two surface with executable contract, product-
user, tooling/docs/parity, and deferred-capability evidence.
