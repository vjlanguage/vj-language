# Tests - Parser

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Test suite for syntax analysis (parser and AST generation).

## Test Categories

### Expression Parsing
- `test_literals.c` - Literal expressions
- `test_binary_ops.c` - Binary operators and precedence
- `test_unary_ops.c` - Unary operators
- `test_function_calls.c` - Function call expressions
- `test_array_access.c` - Array indexing

### Statement Parsing
- `test_declarations.c` - Variable declarations
- `test_assignments.c` - Assignment statements
- `test_control_flow.c` - if, while, for statements
- `test_functions.c` - Function declarations

### Complex Structures
- `test_nested_expressions.c` - Deeply nested expressions
- `test_precedence.c` - Operator precedence
- `test_associativity.c` - Operator associativity

### AST Validation
- `test_ast_structure.c` - AST correctness
- `test_ast_locations.c` - Source location tracking

### Error Handling
- `test_syntax_errors.c` - Syntax error detection
- `test_error_recovery.c` - Error recovery

## Running Tests
```bash
zig build test
```

## Coverage Goal
90%+ code coverage for parser

## Status
🚧 Not yet implemented - Stage 2 task
