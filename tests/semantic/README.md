# Tests - Semantic Analysis

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Test suite for semantic analysis, type checking, and name resolution.

## Test Categories

### Type Checking
- `test_type_inference.c` - Type inference
- `test_type_compatibility.c` - Type compatibility checks
- `test_type_errors.c` - Type error detection
- `test_coercion.c` - Type coercion rules

### Name Resolution
- `test_variable_resolution.c` - Variable name lookup
- `test_function_resolution.c` - Function name lookup
- `test_scope_rules.c` - Scoping rules
- `test_shadowing.c` - Variable shadowing

### Symbol Table
- `test_symbol_table.c` - Symbol table operations
- `test_scope_management.c` - Scope creation/destruction

### Semantic Validation
- `test_return_validation.c` - Return statement validation
- `test_break_continue.c` - Break/continue in loops
- `test_unreachable_code.c` - Unreachable code detection
- `test_unused_vars.c` - Unused variable detection

## Running Tests
```bash
zig build test
```

## Coverage Goal
90%+ code coverage for semantic analyzer

## Status
🚧 Not yet implemented - Stage 3 task
