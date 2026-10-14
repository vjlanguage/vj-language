# vjlanguage Architecture

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Overview

This document describes the architecture and design principles of the vjlanguage compiler and runtime system.

**Last Updated**: August 7, 2026
**Status**: Active architecture reference

## High-Level Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    Source Code (.vj)                        │
└─────────────────────┬───────────────────────────────────────┘
                      │
                      ▼
┌─────────────────────────────────────────────────────────────┐
│                    Lexical Analysis                          │
│  - Tokenization                                              │
│  - Keyword recognition                                       │
│  - Error detection                                           │
└─────────────────────┬───────────────────────────────────────┘
                      │ Token Stream
                      ▼
┌─────────────────────────────────────────────────────────────┐
│                    Syntax Analysis (Parser)                  │
│  - Build Abstract Syntax Tree (AST)                         │
│  - Syntax validation                                         │
│  - Error recovery                                            │
└─────────────────────┬───────────────────────────────────────┘
                      │ AST
                      ▼
┌─────────────────────────────────────────────────────────────┐
│                    Semantic Analysis                         │
│  - Type checking                                             │
│  - Name resolution                                           │
│  - Scope management                                          │
└─────────────────────┬───────────────────────────────────────┘
                      │ Annotated AST
                      ▼
┌─────────────────────────────────────────────────────────────┐
│            Intermediate Representation (IR)                  │
│  - Platform-independent IR                                   │
│  - Optimization passes                                       │
│  - SSA form                                                  │
└─────────────────────┬───────────────────────────────────────┘
                      │
                      ├─────────────────┬─────────────────┐
                      ▼                 ▼                 ▼
              ┌──────────────┐  ┌──────────────┐  ┌──────────────┐
              │  Bytecode    │  │   Native     │  │    WASM      │
              │  Generation  │  │   Codegen    │  │   Backend    │
              └──────┬───────┘  └──────┬───────┘  └──────┬───────┘
                     │                 │                 │
                     ▼                 ▼                 ▼
              ┌──────────────┐  ┌──────────────┐  ┌──────────────┐
              │   Virtual    │  │   Native     │  │   Browser    │
              │   Machine    │  │  Executable  │  │  Execution   │
              │   Runtime    │  │              │  │              │
              └──────────────┘  └──────────────┘  └──────────────┘
```

## Module Structure

### 1. Lexer (`src/lexer/`)

**Responsibility**: Convert source code into tokens

**Key Components**:
- `lexer.c/h` - Main lexer implementation
- `token.c/h` - Token definitions and utilities
- `keywords.c/h` - Keyword table

**Data Flow**:
```
Source Text → Character Stream → Tokens
```

### 2. Parser (`src/parser/`)

**Responsibility**: Build Abstract Syntax Tree from tokens

**Key Components**:
- `llstar_parser.cpp` / `llstar_parser.hpp` - the sole maintained parser
- `vj_grammar_*.cpp` - executable grammar graph and AST actions
- `ast.cpp` / `ast.hpp` - AST node definitions and ownership
- `parser_bridge.cpp` / `parser_bridge.h` - stable LL(*) product bridge

**Design**: Grammar-driven LL(*) parsing with memoization, structured error
recovery, and explicit AST-producing rule actions. Recursive-descent and hybrid
parser implementations are not part of the active architecture.

### 3. Semantic Analyzer (`src/semantic/`)

**Responsibility**: Multi-pass semantic analysis with type checking and validation

**Key Components**:
- `semantic_analyzer.c/h` - Multi-pass coordinator
- `type_checker.c/h` - Type checking with performance optimizations
- `symbol_table.c/h` - Symbol management
- `scope.c/h` - Scope resolution
- `resolver.c/h` - Name resolution
- `type.c/h` - Type system core
- `type_infer.c/h` - Type inference engine

**Multi-Pass Architecture**:
- **Pass 1**: Declaration Collection - Collect all declarations, build symbol table
- **Pass 2**: Type Resolution - Resolve type references, complete type information
- **Pass 3**: Validation - Type checking, control flow, semantic rules

**Data Flow**:
```
AST → Declaration Collection → Symbol Table Built
      → Type Resolution → Type Info Complete
      → Validation → Fully Analyzed Program
```

**Performance Optimizations**:
- **Type Comparison Cache**: Caches results of expensive type compatibility checks
  - Uses type IDs for fast lookup
  - LRU eviction policy when cache is full
  - Configurable cache size (default: 64 entries, max: 1024)
- **Expression Memoization**: Caches type checking results for expressions
  - Avoids re-checking identical expressions
  - Especially effective in loops and repeated patterns
  - Cache size: 128-2048 entries with LRU eviction
- **Fast Path for Primitives**: Optimized handling for primitive types
  - Direct pointer comparison for identical types
  - Special case for primitives without cache overhead
  - Reduces overhead for common cases by ~40%
- **Statistics Tracking**: Performance metrics for optimization tuning
  - Cache hit/miss ratios
  - Fast path effectiveness
  - Expression cache utilization

### 4. Intermediate Representation (`src/ir/`)

**Responsibility**: Platform-independent intermediate code

**Key Components**:
- `ir.c/h` - IR instruction definitions
- `ir_builder.c/h` - IR construction
- `cfg.c/h` - Control flow graph
- `ssa.c/h` - SSA form construction

**Design**: Three-address code in SSA form

### 5. Code Generation (`src/codegen/`)

**Responsibility**: Generate target code

**Key Components**:
- `bytecode.c/h` - Bytecode generation
- `bytecode_emitter.c/h` - Bytecode emission utilities
- `native.c/h` - Native code generation infrastructure
- `optimizer.c/h` - Unified optimization coordinator

**Optimization Passes**:
- `constant_fold.c/h` - Constant folding
- `const_prop.c/h` - Constant propagation
- `dce.c/h` - Dead code elimination
- `cse.c/h` - Common subexpression elimination
- `copy_prop.c/h` - Copy propagation
- `algebraic.c/h` - Algebraic simplification
- `strength_reduce.c/h` - Strength reduction
- `bc_peephole.c/h` - Bytecode peephole optimization
- `opt_pass.c/h` - Pass management
- `backend.c/h` - Backend infrastructure
- `regalloc.c/h` - Register allocation

### 6. Virtual Machine (`src/vm/`)

**Responsibility**: Execute bytecode

**Key Components**:
- `vm.c/h` - VM core
- `interpreter.c/h` - Bytecode interpreter
- `value.c/h` - Value representation
- `stack.c/h` - Call stack

**Design**: Stack-based VM with tagged values

### 7. Runtime System (`src/runtime/`)

**Responsibility**: Memory management and runtime services

**Key Components**:
- `gc.c/h` - Garbage collector
- `allocator.c/h` - Memory allocator
- `string.c/h` - String handling
- `array.c/h` - Array implementation

### 8. Standard Library (`src/stdlib/`)

**Responsibility**: Built-in functions and types

**Key Components**:
- `builtin.c/h` - Built-in functions
- `io.c/h` - I/O operations
- `math.c/h` - Math functions

### 9. Utilities (`src/utils/`)

**Responsibility**: Common utilities and data structures

**Key Components**:
- `arena.c/h` - Arena allocator
- `vector.c/h` - Dynamic array
- `hashtable.c/h` - Hash table
- `buffer.c/h` - String buffer
- `error.c/h` - Error reporting

## Design Principles

### 1. Modularity
- Clear separation of concerns
- Well-defined interfaces between components
- Minimal coupling

### 2. Performance
- Efficient data structures
- Memory pooling and arena allocation
- Optimize hot paths

### 3. Correctness
- Comprehensive error handling
- Extensive testing
- Clear error messages

### 4. Extensibility
- Plugin architecture for backends
- Easy to add new features
- Clear extension points

## Memory Management Strategy

### Compiler Phase
- Arena allocation for temporary data (AST, IR)
- Automatic cleanup after each phase
- Minimal garbage during compilation

### Runtime Phase
- Garbage collection for user objects
- Reference counting for some objects
- Memory pooling for common sizes

## Error Handling

### Compile-Time Errors
- Clear error messages with source location
- Suggestions for fixes when possible
- Multiple error reporting (don't stop at first error)

### Runtime Errors
- Exception system with stack traces
- Graceful error recovery when possible
- Debugging information preservation

## Testing Strategy

### Unit Tests
- Test each module independently
- High code coverage (>85%)
- Fast execution

### Integration Tests
- Test component interactions
- Real-world scenarios
- Performance benchmarks

### End-to-End Tests
- Complete programs
- Cross-platform testing
- Regression tests

## Build System

- CMake for cross-platform builds
- Separate debug and release configurations
- Optional sanitizers and coverage
- Fast incremental builds

## Performance Targets

| Metric | Target | Current Optimizations |
|--------|--------|----------------------|
| Compilation Speed | 10,000+ lines/second | Type cache, expression memoization |
| VM Execution | 50% of native C speed | - |
| Memory Overhead | < 100MB for small programs | Arena allocation, cache limits |
| Startup Time | < 100ms | - |
| Type Check Cache Hit Rate | > 70% | LRU eviction, optimized cache size |

## Future Considerations

- Native code generation via LLVM
- WebAssembly backend
- Parallel compilation
- Incremental compilation

## References

- **Dragon Book**: Compilers: Principles, Techniques, and Tools
- **LLVM**: Architecture and design
- **V8**: JavaScript engine design
- **Zig**: Language and compiler design
