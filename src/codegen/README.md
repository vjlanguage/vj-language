# Code Generation

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Generates executable code from IR - either bytecode for VM or native machine code.

## Components
- `codegen.c/h` - Main code generator
- `bytecode.c/h` - Bytecode emitter
- `register_alloc.c/h` - Register allocation
- `native.c/h` - Native code generation (future)
- `optimizer.c/h` - Code optimization passes

## Generation Targets
- **Bytecode**: For virtual machine execution (primary)
- **Native**: Direct machine code (future, via LLVM)
- **WASM**: WebAssembly (future)

## Optimization Passes
- Constant folding
- Dead code elimination
- Common subexpression elimination
- Strength reduction
- Register allocation

## Status
🚧 Not yet implemented - Stage 4 task

## Dependencies
- IR representation
- Optimization framework

## Next Steps
1. Design bytecode format
2. Implement bytecode emitter
3. Add basic optimizations
4. Implement register allocator
5. Write codegen tests
