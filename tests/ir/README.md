# Tests - Intermediate Representation

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Test suite for IR generation and transformations.

## Test Categories

### IR Generation
- `test_ir_builder.c` - IR builder functionality
- `test_expression_ir.c` - Expression to IR
- `test_statement_ir.c` - Statement to IR
- `test_control_flow_ir.c` - Control flow to IR

### CFG (Control Flow Graph)
- `test_cfg_construction.c` - CFG building
- `test_basic_blocks.c` - Basic block creation
- `test_dominance.c` - Dominance calculation

### SSA Form
- `test_ssa_construction.c` - SSA form construction
- `test_phi_functions.c` - Phi function insertion
- `test_ssa_destruction.c` - SSA to non-SSA

### IR Validation
- `test_ir_verification.c` - IR correctness checks

## Running Tests
```bash
zig build test
```

## Coverage Goal
85%+ code coverage for IR

## Status
🚧 Not yet implemented - Stage 4 task
