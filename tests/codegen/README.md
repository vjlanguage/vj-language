# Tests - Code Generation

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Test suite for code generation and optimization.

## Test Categories

### Bytecode Generation
- `test_bytecode_emit.c` - Bytecode emission
- `test_instruction_encoding.c` - Instruction encoding
- `test_bytecode_verification.c` - Bytecode validation

### Optimizations
- `test_constant_folding.c` - Constant folding
- `test_dead_code_elim.c` - Dead code elimination
- `test_cse.c` - Common subexpression elimination
- `test_strength_reduction.c` - Strength reduction

### Register Allocation
- `test_register_alloc.c` - Register allocation
- `test_spilling.c` - Register spilling

### Code Quality
- `test_generated_code.c` - Generated code correctness
- `test_optimization_effects.c` - Optimization impact

## Running Tests
```bash
zig build test
```

## Coverage Goal
85%+ code coverage for codegen

## Status
🚧 Not yet implemented - Stage 4 task
