# Week 15 — Integration Test Report

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Date: 2026-06-13. Branch: `feature/cpp20-migration-master`. Commit: `dd024d2` (tests) + Day 75 doc closure.

## Executive Summary

Week 15 added three cross-stage integration harnesses covering Lexer→Parser, Semantic→IR→Optimizer, and full Codegen→VM execution. All targeted Week 15 tests pass; `zig build test` completes with exit code 0.

| Layer | Command | Result |
|-------|---------|--------|
| Frontend batch | `zig build test-w15-lexer-parser` | **50/50** example `.vj` parse |
| Midend | `zig build test-w15-midend` | **5/5** semantic + IR + opt |
| Backend | `zig build test-w15-backend` | **36/36** `vj run` on runnable `test_*.vj` |
| Full suite | `zig build test` | **Pass** (all hooked test steps) |

## Day-by-Day Results

### Day 71 — Matrix & TODO audit

- Deliverables: `WEEK15_INTEGRATION_MATRIX.md`, `WEEK15_TODO_AUDIT.md`
- Finding: no migration-blocking TODO/FIXME in project-owned `src/` (excluding vendor)

### Day 72 — Lexer + Parser batch

- Harness: `tests/integration/test_w15_lexer_parser_batch.c`
- Scans up to 50 `.vj` files from `examples/tutorial`, `examples/basic`, `examples/tests`, `examples/demos`
- **50/50** parse without errors

### Day 73 — Semantic + IR + Optimizer

- Harness: `tests/integration/test_w15_midend_integration.c`
- Tests:
  1. `SEMANTIC_ERR_UNDEFINED_TYPE` on invalid type reference
  2. `SEMANTIC_ERR_UNDEFINED_SYMBOL` on undefined identifier
  3. Valid program passes semantic analysis
  4. IR builds from annotated AST
  5. O0→O1→O2 optimizer pipeline retains `IR_RET`
- **5/5** pass

### Day 74 — Codegen + VM (`vj run`)

- Harness: `tests/integration/test_w15_backend_run_batch.c`
- Recursively runs `$VJ_ARTIFACT_ROOT/bin/vj run` on `tests/**/test_*.vj` (8s timeout per file)
- **Excluded paths** (documented, not migration regressions):
  - `tests/debug/` — semantic reproducers, hangs, intentional abort
  - `tests/express/` — cross-module struct field access (known bug in `CLAUDE.md`)
- **Fix applied**: added `stdlib/testMod.vj` so `tests/misc/testCrossMod.vj` resolves imports
- **36/36** runnable files pass

### Day 75 — Full suite & closure

- `zig build test` — exit code 0 (2026-06-13 verification)
- Week 15 integration matrix and migration log updated

## Backend Batch — File Inventory

| Category | Count | Notes |
|----------|-------|-------|
| Total `tests/**/test_*.vj` | 97 | Full tree |
| Excluded `tests/debug/` | 61 | Repro / debug |
| Excluded `tests/express/` | 10 | Cross-module struct |
| **Runnable batch** | **36** | misc, bugs, generics, stdlib, module, parser, variables, codegen |

## Known Gaps (post–Week 15)

1. **Cross-module struct field access** — blocks most `tests/express/` programs; tracked in `CLAUDE.md`
2. **`tests/integration/integration.c`** — stale full-pipeline helper, not wired to `build.zig`
3. **Example program sweep** — tutorial/demos not yet in dedicated CI step (partially covered by Day 72 parser batch)
4. **Class refactors** — deferred per migration plan (TestRunner, DebugServer, etc.)

## Commands

```bash
zig build test-w15-lexer-parser
zig build test-w15-midend
zig build test-w15-backend
zig build test
```

## Week 16 Entry Criteria

- Week 15 integration tests green on default C++20 build flags
- Proceed to benchmark baseline (`make benchmark`) per `cpp-migration-steps.md` Day 76
