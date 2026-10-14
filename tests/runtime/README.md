# Tests - Runtime System

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Test suite for runtime system including memory management and garbage collection.

## Test Categories

### Memory Management
- `test_allocator.c` - Memory allocation
- `test_arena.c` - Arena allocator
- `test_heap.c` - Heap management

### Garbage Collection
- `test_gc_basic.c` - Basic GC functionality
- `test_gc_cycles.c` - Cyclic reference handling
- `test_gc_stress.c` - GC under stress
- `test_gc_performance.c` - GC performance

### Runtime Types
- `test_type_system.c` - Runtime type information
- `test_type_checking.c` - Dynamic type checking

### Exception Handling
- `testExceptions.c` - Exception throw/catch
- `test_stack_traces.c` - Stack trace generation

### Memory Safety
- `test_memory_leaks.c` - Memory leak detection
- `test_double_free.c` - Double free detection
- `test_use_after_free.c` - Use-after-free detection

## Running Tests
```bash
zig build test
valgrind ./tests  # Memory leak checking
```

## Coverage Goal
90%+ code coverage for runtime

## Status
🚧 Not yet implemented - Stage 5 task
