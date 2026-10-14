# VJ Stage Four — Tool CLI and Failure Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner tasks:** `VJLANG-LT-035.1`, `VJLANG-LT-035.2`  
**Status:** Commands, help/config surface, and stable exit codes locked for the
Stage Four tool product. Failure matrix `035.3`; actionable diagnostics `035.4`.

## Commands and arguments

| Surface | Contract |
|---|---|
| Program | `vjtool` (synthetic argv until public `std.args`) |
| Subcommands | `scan`, `check` |
| Global options | `--help` / `-h`, `--config <file>` |
| Help | Exit `0`; hint `try: vjtool [--subcommand] --help` |
| Config | JSON object requiring `workDir` |

Foundation `testCliCompilerToolFixture.vj` remains the CLI convention smoke.
Stage Four owns `tests/misc/testStageFourToolCli.vj` for product failure
behavior layered on the Stage Four tool scan identity.

## Stable exit-code mapping

| Code | Name | Meaning |
|---|---|---|
| `0` | `EXIT_OK` | Success / help |
| `1` | `EXIT_GENERAL` | Aggregated scan failure / partial failure |
| `2` | `EXIT_USAGE` | Unknown option/subcommand, missing args |
| `3` | `EXIT_CONFIG` | Missing/invalid config |
| `4` | `EXIT_IO` | Missing path, permission denied, empty scan target |
| `5` | `EXIT_TIMEOUT` | Reserved (bounded wait expiry; not claimed as product SLA) |

## Failure matrix (035.3)

1. Malformed argv → `EXIT_USAGE` + `usageError` diagnostic.
2. Missing file / workdir → `EXIT_IO` + `ioError` diagnostic.
3. Permission denied on target → `EXIT_IO` + `permissionDenied` diagnostic.
4. Partial results: one good scan + one failure → `EXIT_GENERAL`, progress
   retained, diagnostics list both outcomes.

## Actionable diagnostics (035.4)

Shape: `vjtool: <kind>: <message>` plus help hint when usage fails.
Diagnostics must name the path or option key; must not embed secret values.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_tool_cli_contract.py
make check-vj-stage-four-tool-cli
```
