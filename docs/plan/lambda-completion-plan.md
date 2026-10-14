# Lambda Completion Plan: 85% → 100% ✅ COMPLETED

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical supporting planning record.** This document preserves pre-C++20-convergence context and is not a current task-status, implementation-ownership, grammar-contract, product-priority, or release-scope authority. Use the current authoritative plans instead.

**Status**: All 3 phases implemented and tested (2026-02-26)

## Summary

Three features were completed to finish lambda support:
1. **Lambda variable invocation** — `let f = (x) => x + 1; f(5)` ✅
2. **Context-based type inference** — infer lambda param types from assignment/argument context ✅
3. **Direct lambda invocation** — `((x) => x + 1)(5)` ✅

## Changes Made

### `src/semantic/semantic_analyzer.c`
1. **DECL_VARIABLE** (~line 2665): When a variable with no type annotation is initialized with a lambda, calls `semantic_analyze_lambda()` directly instead of the generic TypeChecker path — ensures `inferred_type` is set and params are registered in scope.
2. **EXPR_CALL** (~line 3322): Removed `param_types != NULL` guard so variables with `TYPE_FUNCTION` (not just `SYMBOL_FUNCTION`) are callable. Added `EXPR_LAMBDA` and `EXPR_GROUPING(EXPR_LAMBDA)` callee handling to extract `callee_type` for argument inference.

### `src/ir/ir_builder.c`
3. **`translate_call_expr` fallback path** (~line 2318): When `func_val->type` is not `IR_TYPE_FUNCTION` (closures return `IR_TYPE_PTR`), recovers the proper function type from the callee's AST — `lambda->inferred_type` for lambda/grouping callees, `sym->type` for identifier callees. Allows `build_call` to correctly determine return types.

### `tests/semantic/testLambda_semantic.c`
4. Added 4 new tests:
   - `lambda_variable_invocation_semantic` — `let f = (x: int) => x * 2; f(5)` through semantic analysis
   - `direct_lambda_invocation_parse` — `((x: int) => x * 2)(5)` produces correct AST
   - `direct_lambda_invocation_semantic` — direct invocation passes semantic analysis
   - `lambda_no_type_annotation_variable` — lambda without type annotations doesn't crash

### No changes needed
- **Phase 2** (context-based inference) was already fully implemented via `semantic_analyze_lambda`'s `expected_type` parameter
- **Bytecode emitter** — indirect call path (`emit_load_value` for register values) already worked
- **VM** — `call_value()` → `call_closure()` dispatch already worked
