# Generic Constraints & Pattern Matching Completion Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical supporting planning record.** This document preserves pre-C++20-convergence context and is not a current task-status, implementation-ownership, grammar-contract, product-priority, or release-scope authority. Use the current authoritative plans instead.

## ✅ DONE — 2026-02-26

All items implemented. All tests pass.

### A1: Constraint Error Messages
- `last_constraint_error` in `TypeContext` — detailed diagnostics on instantiation failure

### A2: Structural Interface Checking
- `type_satisfies_constraint()` falls back to structural duck-typing via `type_struct_implements_interface_basic()`

### A3: Constraint Inference
- Walks generic function bodies to infer `Comparable`/`Equatable`/`Hashable` from operator usage
- Explicit constraints resolved from `ASTTypeParam.constraint`; inferred only when absent

### B1: Unreachable Pattern Detection
- `PatternCoverageSet` tracks covered values; warns on unreachable match arms

### B2: Nested Destructuring Polish
- Recursive `generate_pattern_comparison()` handles all 9 pattern kinds
- `translate_match_expr` refactored from ~550 to ~85 lines

### Files
- `include/vj/type.hpp`, `src/semantic/type.c`, `src/semantic/semantic_analyzer.c`, `src/ir/ir_builder.c`

