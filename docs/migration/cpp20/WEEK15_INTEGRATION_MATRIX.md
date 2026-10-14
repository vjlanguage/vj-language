# Week 15 — Cross-Module Integration Test Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Status: **Complete** (2026-06-13). Maps pipeline stages to automated coverage.

## Pipeline Stages

| Stage | Responsibility | Primary C/C++ sources | Automated coverage |
|-------|----------------|----------------------|-------------------|
| Lexer | Tokenization | `src/lexer/*` | `test_lexer*`, `test_lexer_comprehensive`, Week 15 batch |
| Parser | AST construction | `src/parser/*` | `test_parser*`, `test_hybrid_examples`, Week 15 batch |
| Semantic | Types, symbols | `src/semantic/*` | `test_semantic*`, `test_generics_semantic`, `testInterface_semantic` |
| IR | IR lowering | `src/ir/*` | `test_ir*`, `test_opt_integration` |
| Optimizer | IR/opt passes | `src/codegen/optimizer*` | `test_optimizer*`, `test_opt_integration` |
| Codegen | Bytecode emit | `src/codegen/bytecode*` | `test_bytecode*`, `test_codegen*` |
| VM / Runtime | Execution | `src/vm/*`, `src/runtime/*` | `test_vm*`, `test_repl`, `test_mem_integration` |
| Tooling | REPL, fmt, pm, doc | `src/repl/*`, `src/format/*`, `src/package/*`, `src/docgen/*` | `test-repl`, `vjfmt`, `test-package`, `test-docgen` |

## Cross-Stage Integration Tests (existing)

| Test target | Stages covered | Notes |
|-------------|----------------|-------|
| `test_generics_integration` | Lexer → Parser → Semantic → Monomorph | Generic pipeline |
| `test_semantic_analyzer` | Parser → Semantic | Analyzer integration |
| `test_opt_integration` | IR → Optimizer | Pass combination |
| `test_mem_integration` | Runtime ↔ VM | Memory/GC integration |
| `test_native_linker_integration` | Codegen → native | LLVM linker path |
| `test_hybrid_examples` | Lexer → Parser (RD / Hybrid) | `examples/basic/` |
| `test_w15_lexer_parser_batch` | Lexer → Parser | 50 example `.vj` files (Day 72) |
| `test_w15_midend_integration` | Parser → Semantic → IR → Opt | Type errors + O0–O2 smoke (Day 73) |
| `test_w15_backend_run_batch` | Full pipeline → VM | `vj run` on 36 runnable `test_*.vj` (Day 74) |

## Week 15 Additions

| Day | Focus | Deliverable |
|-----|-------|-------------|
| 71 | Matrix + TODO audit | This doc + `WEEK15_TODO_AUDIT.md` |
| 72 | Frontend batch | `tests/integration/test_w15_lexer_parser_batch.c`, `zig build test-w15-lexer-parser` |
| 73 | Semantic + IR + opt | Extend batch or dedicated semantic error suite |
| 74 | Codegen + VM | `vj run` sweep on runnable `tests/**/test_*.vj` |
| 75 | Report + full `zig build test` | `WEEK15_INTEGRATION_REPORT.md` |

## Gaps / follow-ups

- `tests/integration/integration.c` — full pipeline helper exists but is **not wired** to `build.zig`; APIs partially stale. Prefer stage-specific integration tests until refreshed.
- End-to-end `vj run` on runnable `tests/**/test_*.vj` covered by `test-w15-backend` (Day 74). Express/debug paths excluded by design.
- C++20 default build flags cover most modules; rollback per module via `-Duse_cpp_*=false`.

## Commands

```bash
zig build test-w15-lexer-parser   # Week 15 Day 72 batch
zig build test-w15-midend         # Week 15 Day 73 semantic+IR+opt
zig build test-w15-backend        # Week 15 Day 74 vj run batch
zig build test-docgen
zig build test-package
zig build test-repl
zig build test-generics-integration
zig build test                    # full suite (all hooked steps)
```
