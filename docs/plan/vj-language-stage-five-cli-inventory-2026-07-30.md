# VJ Stage Five — CLI and Tool Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner tasks:** `VJLANG-LT-038.1`, `VJLANG-LT-038.2`, `VJLANG-LT-038.3`  
**Status:** Command inventory, stable surface, and public vs development-only
separation locked for Stage Five governance. Smoke gate is `038.4`.

## 038.1 Inventory by role

### Primary entrypoint `vj` (shipped in `$VJ_ARTIFACT_ROOT/bin/vj`)

| Role | Command | Notes |
|---|---|---|
| Runner | `vj run` | Execute `.vj` / named scripts |
| Compiler / builder | `vj build`, `vj release` | Native/project build; `release` is optimized shorthand |
| Tester | `vj test` | Discover/run test files |
| Formatter | *(via aux)* `vjfmt` | Separate binary; not a `vj` subcommand |
| Diagnostics / dump | `vj lex`, `vj dump` | Tokens / AST / IR / bytecode |
| Debugger | `vj debug`, `vj debug-server` | JSON-stdio and TCP debug servers |
| Profiler | `vj profile` | Profile report emission |
| REPL | `vj repl` | Interactive shell |
| Workflow control plane | `vj workflow` | Durable local workflow; product surface separate from language foundation |
| Meta | `vj help`, `vj version`, `-h/--help`, `-V/--version` | Stable |

### Auxiliary binaries present in developer `$VJ_ARTIFACT_ROOT/bin`

| Binary | Role |
|---|---|
| `vjc` | Compiler-oriented aux CLI |
| `vjbuild` | Build aux CLI |
| `vjfmt` | Formatter |
| `vjdoc` | Documentation tool |
| `vjpm` | Package manager |
| `vj-executor`, `vj-workflow-source-api` | Workflow product binaries |

## 038.2 Stable names, output, and exit codes (public `vj`)

| Surface | Contract |
|---|---|
| Identity | `vj --version` / `vj version` exit `0`; print version banner |
| Help | `vj --help` / `vj help` exit `0`; list subcommands above |
| Unknown command | Non-zero exit (`1`); stderr includes `Unknown command` and help hint |
| Run | `vj run <file.vj>` exit `0` on success for accepted fixtures |
| Build | `vj build <file.vj> --emit exe -o <path>` exit `0` on success |
| Forbidden claim | Aux binaries are not automatically public because they exist in `zig-out` |

Exact portable release packaging remains `039`. This inventory freezes names and
exit-code classes for the language foundation Stage Five gate.

## 038.3 Public vs development-only

Aligned with `docs/plan/vj-product-direction-2026-07-18.md`:

| Tier | Tools |
|---|---|
| Public stable (after release gates) | `vj`; then `vjc`, `vjbuild`, `vjfmt`, `vjdoc` when their release gates pass |
| Explicitly excluded until promotion | `vjpm`, test binaries, benchmarks, profilers as standalone products, debug tools |
| Development / product-adjacent | `vj dump`, `vj lex`, `vj debug*`, `vj profile`, `vj-executor`, `vj-workflow-source-api` |

Stage Five foundation smoke proves the **public primary** `vj` surface only.
Aux binaries may exist in the tree without becoming public claims.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_five_cli_inventory_contract.py
make check-vj-stage-five-cli-inventory
```
