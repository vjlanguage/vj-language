# Tests - Virtual Machine

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Test suite for virtual machine and bytecode interpreter.

## Test Categories

### VM Execution
- `test_vm_init.c` - VM initialization
- `test_instruction_dispatch.c` - Instruction execution
- `test_stack_operations.c` - Stack manipulation
- `test_function_calls.c` - Function calling

### Bytecode Interpretation
- `test_arithmetic.c` - Arithmetic operations
- `test_comparison.c` - Comparison operations
- `test_control_flow.c` - Jumps and branches
- `test_memory_ops.c` - Load/store operations

### Performance
- `test_vm_performance.c` - Execution speed benchmarks
- `test_dispatch_overhead.c` - Dispatch performance

### Integration
- `test_gc_integration.c` - VM with GC
- `test_runtime_integration.c` - VM with runtime

### Edge Cases
- `test_stack_overflow.c` - Stack overflow handling
- `test_infinite_loops.c` - Infinite loop detection

## Running Tests
```bash
zig build test
```

## Coverage Goal
90%+ code coverage for VM

## Status
🚧 Not yet implemented - Stage 5 task
