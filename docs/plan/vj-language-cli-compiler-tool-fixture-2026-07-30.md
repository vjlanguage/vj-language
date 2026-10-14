# VJ CLI Compiler-Tool Fixture

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-020.5`  
**Status:** Durable fixture implemented against `VJLANG-LT-020.1`–`020.4`.
Public `std.args` / `std.process.exit` remain unshipped; the fixture uses
synthetic argv and returns process status from `main`.

## Product shape

`tests/misc/testCliCompilerToolFixture.vj` models a small compiler/automation
tool (`vjtool`) that:

1. Classifies synthetic argv for `--help`, unknown options, subcommands
   `scan`/`check`, and `--config` (`020.1`/`020.2`).
2. Maps outcomes to exit codes `0`–`5` (`020.3`).
3. Formats stderr-oriented diagnostics as
   `<program>: <kind>: <message>` with help hints (`020.4`).
4. Treats missing config as `configError` (3) and missing scan targets as
   `ioError` (4).
5. Publishes machine-readable completion lines for scan/check/help/config and
   `--generate-completion` bash|zsh (`020.4`).
6. Performs a real CWD `build.zig` scan on success paths.

## Evidence

- Fixture: `tests/misc/testCliCompilerToolFixture.vj`
- Gate: `scripts/checks/language/check_vj_cli_compiler_tool_fixture_vm_native.sh`
- Upstream contracts: `check_vj_cli_*_contract.py` for 020.1–020.4

## Honest limits

- Does not call unshipped `std.args.args()`; argv is fixture-supplied.
- Does not call unshipped `std.process.exit`; `main` returns the code.
- Does not emit real shell completion scripts; it asserts completion data.
- Host `vj` CLI inventory is out of scope.

## Verification

```bash
./scripts/checks/language/check_vj_cli_compiler_tool_fixture_vm_native.sh
```
