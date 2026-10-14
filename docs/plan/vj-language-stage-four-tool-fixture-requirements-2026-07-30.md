# VJ Stage Four — Compiler/Automation Tool Fixture Requirements

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-034.1`  
**Status:** Requirements locked for the durable Stage Four tool product.
Implementation `034.2`; cancel/progress/logging/exit `034.3`; large-input and
failure verify `034.4`; regression preservation `034.5`.

## Purpose

Define the **smallest complete** durable compiler/automation tool that scans
files, emits typed diagnostics, admits parallel scan tasks, and exits with a
stable code. Foundation `testToolProductFixture.vj` and
`testCliCompilerToolFixture.vj` remain supporting smoke/CLI-contract fixtures;
Stage Four owns a separate durable product fixture.

## Capability needs

| Area | Requirement |
|---|---|
| File scan | Walk a work tree (temp dir); read file sizes / existence via `std.fs` |
| Parse | Treat `.vj` text presence as a parse-ready unit (no inventing a second parser API) |
| Diagnostic | Structured `{code, path, message}` records; actionable strings |
| Parallel | Multiple `std.task` scan admissions; owner-pumped |
| Cancel | Cancel at least one unused scan before completion |
| Progress | Count completed / failed / cancelled units |
| Logging | In-process log records (`016` shape) until `std.log` ships |
| Exit codes | `0` success; `1` scan failure; `2` usage/config (reserved for `035`) |

## Non-goals

1. Public `std.args` / full CLI parser (contracts exist; `035` owns CLI validation).
2. Real compiler frontend reimplementation inside the fixture.
3. Remote package install as part of the tool identity (`040`).

## Proposed identity

| Item | Path |
|---|---|
| Fixture | `tests/misc/testStageFourToolProduct.vj` |
| Gate | `scripts/checks/stages/check_vj_stage_four_tool_product_vm_native.sh` |
| Makefile | `make check-vj-stage-four-tool` |

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_tool_fixture_requirements_contract.py
```
