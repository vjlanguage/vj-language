# Stage 9B: VJ CamelCase Naming Convergence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This file is the launch-blocking work order for making VJ source code read like VJ, not like transplanted C.

If this file is not complete, VJ is not ready for enterprise-facing GA positioning.

## Decision

VJ source code is `camelCase`-first:

- files: `lowerCamelCase.vj`
- functions: `lowerCamelCase`
- variables/fields: `lowerCamelCase`
- types: `PascalCase`

`snake_case` is acceptable for repository implementation code in `C/C++`, but not as the primary style for the VJ language surface.

## Why this is launch-blocking

Enterprise buyers will judge the language from:

- standard library APIs
- examples
- tutorials
- generated docs
- linter/style diagnostics

If those surfaces still look like C helper code, the product story is internally contradictory.

## Baseline snapshot (2026-06-19)

Machine scan across `stdlib/`, `tests/`, and `examples/`:

- total `.vj` files: `347`
- `.vj` files with underscore in filename: `328`
- total VJ function declarations found: `11,520`
- function declarations containing underscore: `10,480`
- total struct declarations found: `325`

By area:

- `stdlib`: `43` files, `17` underscore filenames
- `tests`: `118` files, `118` underscore filenames
- `examples`: `204` files, `193` underscore filenames

This confirms the current VJ surface is still predominantly `snake_case`.

### Launch scope current scan (2026-06-19)

`python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib` reports:

- files_total=45
- files_with_underscore=0
- public_funcs_total=582
- public_funcs_with_underscore=0
- modules_total=0
- modules_with_underscore=0
- structs_total=65
- baseline entries=0

This means launch-scope export names are compliant by gate definition; all legacy snake_case exported aliases in this scope were removed in this step.

## Launch-scope rules

Before GA:

- all launch-scope standard-library modules must expose camelCase-first public APIs
- all launch-scope examples/tutorials must use camelCase naming
- all launch-scope `.vj` filenames must be migrated to camelCase unless explicitly exempted as historical repro fixtures
- linter/style rules must enforce camelCase for VJ, not snake_case
- compatibility aliases must be tracked and intentionally temporary

## Launch scope

Priority 0:

- `stdlib/std/**`
- `stdlib/express/**`
- examples used in docs, landing demos, install flow, or first-run experience
- tests that define canonical public usage patterns
- linter/style/formatter docs that mention VJ naming

Priority 1:

- remaining `examples/**`
- stable regression tests outside `tests/debug/**`

Priority 2:

- historical repros and debug fixtures

## Tasks

- [x] Freeze the naming policy in docs:
  - [x] make camelCase the canonical VJ source style
  - [x] explicitly scope snake_case docs to C/C++ implementation code only
- [x] Audit all docs that currently tell users VJ should be snake_case:
  - [x] `docs/standards/style-guide.md`
  - [x] `docs/standards/coding-standards.md`
  - [x] `docs/CONTRIBUTING.md`
  - [x] `src/semantic/linter.cpp`
  - [x] `tests/semantic/test_linter.cpp`
- [x] Replace VJ style enforcement rules in the linter/tooling:
  - [x] `VJ_RULE_NAMING_VARIABLE`
  - [x] `VJ_RULE_NAMING_FUNCTION`
  - [x] add file-name and module-name style checks for `.vj` (`.vj` filename + `mod` declarations)
- [x] Add a machine-checkable GA gate:
  - [x] fail on new underscore filenames in launch-scope `.vj`
  - [x] fail on public `snake_case` function declarations in launch-scope `.vj`
  - [x] produce a report with remaining exempted legacy symbols
- [x] Rename launch-scope stdlib public APIs to camelCase
- [x] Remove legacy snake_case compatibility alias exports from launch-scope `stdlib/express`
- [x] Rename remaining launch-scope VJ declarations to consistent camelCase semantics
- [x] Update imports/usages/tests/examples in launch-facing docs/examples
- [x] Decide the temporary compatibility window:
  - [x] Hard break policy for GA scope: new `snake_case` APIs are rejected in launch gate.
  - [x] Existing launch-scope debt must be explicitly labeled as migration allowlist debt.
  - [x] Exceptions are tracked as `[ ]` items here and reviewed at GA candidate time.
  - [x] Removal deadline: each tracked exception must have a module owner and a concrete removal task before tagging GA candidate.
- [x] Ensure generated docs and reference docs show camelCase only (launch scope)
- [x] Re-run naming scan and record the remaining exempted debt

## Suggested execution order

Phase 1: policy and tooling

- document the rule
- update linter rule intent
- add scan script / gate command

**Implemented baseline gate (2026-06-19)**

- Named command: `zig build test-vj-camelcase-gate`
- Main script: `scripts/checks/language/check_vj_camelcase.py`
- Baseline file: `scripts/checks/language/data/vj_camelcase_launch_baseline.txt`
- Current enforced scope:
  - `stdlib/std/**/*.vj` filename policy
  - `stdlib/express/**/*.vj` filename policy
  - `export func` public declarations under those roots
  - `mod` declarations under those roots (lowerCamelCase names)
- Current frozen debt captured in the baseline:
  - launch scope `underscore` filenames: `0`
  - launch scope exported underscore function names: `0`
  - launch scope `mod` declarations with underscores: `0`
  - launch-scope baseline entries: `0`
- Gate behavior:
  - existing baseline debt is reported but allowed
  - newly introduced launch-scope snake_case entries fail the build

Phase 2: launch-scope standard library

- `stdlib/std/**`
- `stdlib/express/**`
- imports and direct tests

Phase 3: docs/examples/tutorials

- examples used in public documentation
- install/quickstart snippets
- tutorial module names and function names

Phase 4: long-tail cleanup

- remaining tests
- historical fixtures with explicit exemptions

## Exemptions

### Current launch-scope compatibility aliases (explicit debt)

- [x] Snake_case exported compatibility aliases removed from launch-scope files:
  - `stdlib/std/**/*.vj`
  - `stdlib/express/**/*.vj`

- [ ] Remaining non-underscore legacy naming is documented as next cleanup wave:
  - old alias names that are lowerCamelCase-only (for example `handle`) that keep compatibility with prior docs/examples but are no longer required by launch gate.
  - these are tracked separately as user-facing docs/examples migration tasks.

Allowed only with explicit comment or allowlist entry:

- crash repro fixtures in `tests/debug/**`
- compatibility shims that exist only for a defined migration window
- third-party or vendored content

Exemptions are debt, not a second naming standard.

## Exit evidence

- [x] GA launch-scope VJ APIs are camelCase-first
- [x] GA launch-scope `.vj` filenames are camelCase-first
- [x] linter/style docs no longer describe VJ functions as snake_case
- [x] one named gate command fails on new snake_case VJ declarations
- [x] remaining exceptions are documented, justified, and non-GA
