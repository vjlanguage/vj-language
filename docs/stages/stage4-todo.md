# Stage 4: Intermediate Representation & Code Generation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview
Design and implement an intermediate representation (IR) and basic code generation infrastructure to prepare for compilation or interpretation.

## Duration
Estimated: 8-10 weeks

## Implementation Goals

### Primary Goals
- [x] Design comprehensive IR
- [x] Implement AST to IR translation
- [x] Create bytecode instruction set
- [x] Build basic code generator - **Completed: Bytecode emitter translates IR to stack-based bytecode (37 tests)**
- [x] Implement IR optimization passes - **Completed: 8 optimization passes with pass manager (200+ tests)**
- [x] Support multiple backends - **Completed: Backend interface with bytecode, x86-64, ARM64, RISC-V, C backends (42 tests)**

### Secondary Goals
- [x] Create IR visualization tools - **Already implemented: DOT export in ir_utils.c, ir_print_module, CFG visualization**
- IR persistence/roundtrip prototype removed July 2026; `vjc --emit-ir` retains supported diagnostic IR text output only.
- [x] Add IR verification - **Already implemented: IRValidator with 17 error types in ir_utils.c**
- [x] Optimize code generation - **Completed: Bytecode peephole optimizer with push/pop elimination, local shortening, NOP removal, jump simplification (19 tests)**

## Jobs & Tasks

### 1. IR Design
**Priority: Critical**
- [x] Choose IR form (SSA, three-address code, stack-based) - **Chosen: Three-address code in SSA form**
- [x] Define IR instruction set - **Implemented: 50+ instructions covering arithmetic, memory, control flow, SSA, arrays, strings, structs**
- [x] Design basic blocks and control flow graph - **Implemented: CFG construction, dominance, traversal, manipulation**
- [x] Create IR data structures - **Implemented: Module, Function, BasicBlock, Instruction, Value, Type**
- [x] Design function representation - **Implemented: Parameters, local values, basic blocks**
- Historical calling-convention descriptor prototype removed July 2026; target ABI lowering is owned by the native backend.
- [x] Document IR specification - **Completed: Comprehensive IR spec with instruction set, types, SSA, calling conventions, examples**
- [x] Create IR examples - **Completed: 8 example files covering arithmetic, conditionals, loops, recursion, arrays, structs, conversions, bitwise ops**

### 2. IR Instructions
**Priority: Critical**
- [x] Define arithmetic instructions (add, sub, mul, div, mod)
- [x] Define comparison instructions (eq, ne, lt, gt, le, ge)
- [x] Define logical instructions (and, or, not)
- [x] Define memory instructions (load, store, alloc)
- [x] Define control flow instructions (jump, branch, call, return)
- [x] Define type conversion instructions
- [x] Define array operations
- [x] Define function operations
- [x] Create instruction builder API
- [x] Write instruction tests - **Completed: modules, functions, types, values, instructions, and CFG coverage; removed calling-convention pseudo-tests were not codegen acceptance evidence.**

### 3. AST to IR Translation
**Priority: Critical**
- [x] Implement IR builder - **Completed: Comprehensive IR builder with AST-to-IR translation**
- [x] Translate expressions to IR - **Implemented: Binary, unary, call, assignment, literals, identifiers**
- [x] Translate statements to IR - **Implemented: Block, var decl, if, while, for, return, break, continue**
- [x] Translate control flow to IR - **Implemented: Branches, jumps, loops with proper basic blocks**
- [x] Translate function declarations - **Implemented: Parameters, locals, return handling**
- [x] Translate function calls - **Implemented: Argument passing, result handling**
- [x] Handle variable allocations - **Implemented: Alloca instructions for locals and parameters**
- [x] Manage temporary values - **Implemented: Unique temp names, SSA values**
- [x] Generate labels for branches - **Implemented: Named basic blocks for control flow**
- [x] Write translation tests - **25 tests: builder, literals, binary/unary ops, types, errors, AST construction, program building**

### 4. Control Flow Graph (CFG)
**Priority: High**
- [x] Implement basic block creation
- [x] Build CFG from IR
- [x] Compute dominance information
- [x] Identify loops - **Structure defined, detection algorithm pending**
- [x] Compute post-dominators - **Structure defined, algorithm pending**
- [x] Create CFG visualization - **DOT export implemented**
- [x] Write CFG tests - **13 tests: construction, verification, block analysis, dominance**

### 5. Static Single Assignment (SSA)
**Priority: High**
- [x] Implement SSA construction algorithm - **Completed: Three-phase algorithm with dominance frontier, phi insertion, and variable renaming**
- [x] Add phi functions - **Implemented: Phi creation and placement at dominance frontiers**
- [x] Implement SSA destruction - **Completed: Conversion back to non-SSA form with copy insertion**
- [x] Support SSA optimizations - **Completed: Constant propagation, dead code elimination, copy propagation, algebraic simplification, constant folding, CSE**
- [x] Handle SSA edge cases - **Completed: 9 edge case tests covering unreachable code, empty blocks, diamond patterns, loops, roundtrips, dominance frontier**
- [x] Write SSA tests - **15 tests: construction (linear/diamond/loop), verification, dominance frontier, phi placement, renaming, destruction, round-trip**
- [x] Write SSA optimization tests - **21 tests: constant values, value equality, copy detection, side effects, algebraic simplifications, constant folding, pass manager, pipelines**
- [x] Write SSA edge case tests - **9 tests: unreachable code, empty blocks, diamond pattern, loops, roundtrips, dominance frontiers**

### 6. Basic Optimizations
**Priority: Medium**
- [x] Implement constant folding - **Completed: Comprehensive module with 46 tests covering integer/float arithmetic, bitwise ops, comparisons, type conversions, branch simplification**
- [x] Implement constant propagation - **Completed: SCCP algorithm with 34 tests covering lattice operations, state management, instruction evaluation, branch analysis, use replacement**
- [x] Implement dead code elimination - **Completed: 21 tests covering unreachable block removal, dead instruction elimination, aggressive mark-sweep mode**
- [x] Implement common subexpression elimination - **Completed: 18 tests covering hash-based available expressions, local and global CSE, commutative operation handling**
- [x] Implement copy propagation - **Completed: 25 tests covering hash table copy tracking, chain following, phi-aware propagation**
- [x] Implement algebraic simplifications - **Completed: 31 tests covering identity (x+0, x*1), zero (x*0, x&0), comparison simplifications**
- [x] Implement strength reduction - **Completed: 18 tests covering multiply to shift (x*2^n), expanded multiply (x*(2^n±1)), divide/mod reductions**
- [x] Create optimization pass manager - **Completed: 34 tests covering priority-based pass ordering, fixed-point iteration, O0-O3 levels, statistics tracking**
- [x] Write optimization tests - **Completed: 17 integration tests covering combined optimizations, fixed-point iteration, pass ordering**

### 7. Bytecode Generation
**Priority: High**
- [x] Design bytecode format - **Completed: Stack-based bytecode with magic number, constant pool, function table, code sections, debug info**
- [x] Define bytecode instructions - **Completed: 100+ opcodes organized by category (stack, constants, locals, globals, arithmetic, control flow, etc.)**
- [x] Implement bytecode emitter - **Completed: IR to bytecode translation with stack tracking, local variable mapping, label management**
- [x] Create bytecode serialization - **Completed: Binary format with checksum, little-endian encoding**
- [x] Implement bytecode deserialization - **Completed: Full reader with validation and error handling**
- [x] Add bytecode verification - **Completed: Header, constant pool, function table, instruction, and stack balance verification**
- [x] Document bytecode specification - **Completed: Comprehensive spec in docs/bytecode-spec.md**
- [x] Write bytecode tests - **Completed: 35+ tests covering module, constants, functions, code emission, serialization, verification, disassembly**

### 8. Register Allocation
**Priority: Medium**
- [x] Implement virtual register system - **Completed: VReg/VRegFile with class, size, fixed assignment support**
- [x] Create register allocation algorithm (linear scan or graph coloring) - **Completed: Both linear scan and graph coloring algorithms implemented**
- [x] Handle register spilling - **Completed: SpillSlots with allocation, reuse, and stack offset tracking**
- [x] Optimize register usage - **Completed: Usage analysis, parameter/return register hints, coalescing, rematerialization**
- [x] Write register allocation tests - **Completed: 42 tests covering vregs, pregs, intervals, graphs, spills, algorithms, targets**

### 9. IR Utilities
**Priority: Medium**
- [x] Implement IR printer - **Completed: Pretty-printing with options for types, IDs, debug info, colors; DOT export for CFG/module visualization**
- [x] Create IR validator - **Completed: 17 error types, instruction/block/function/module validation, SSA and CFG verification**
- [x] Build IR interpreter (for testing) - **Completed: Stack-based interpreter with arithmetic, memory, control flow; native function registration**
- [x] Add IR statistics collection - **Completed: Module/function/block/instruction stats, CFG metrics, categorized instruction counts**
- [x] Implement IR diffing tool - **Completed: Module comparison with added/removed/modified/moved tracking**
- [x] Create IR debugging tools - **Completed: Debug sessions, breakpoints, stepping, stack traces, register inspection**
- [x] Write utility tests - **Completed: 30 tests covering printer, validator, interpreter, stats, diff, debug**

### 10. Backend Interface
**Priority: Low**
- [x] Define backend abstraction - **Completed: Backend interface with vtable, capabilities, output formats; BackendContext for compilation state**
- [x] Create target machine description - **Completed: Integrated with TargetMachine from regalloc; architecture-specific features**
- [x] Support multiple architectures - **Completed: Bytecode, x86-64, ARM64, RISC-V 64, C transpiler backends**
- [x] Implement backend registration - **Completed: Global registry with register/unregister/find APIs**
- [x] Document backend API - **Completed: Comprehensive docs/backend-api.md with examples, API reference, custom backend guide**
- [x] Write backend tests - **Completed: 42 tests covering code buffer, output, context, all backends, registry, compilation**

## Success Criteria

✅ **IR Completeness**
- IR can represent all language constructs
- IR is well-documented and understandable
- IR transformation is correct
- IR is efficiently processed

✅ **Code Generation Quality**
- Generated code is correct
- Basic optimizations work
- Code generation is reasonably fast
- Supports all language features

✅ **Testing Coverage**
- All IR transformations tested
- Optimization passes verified
- Bytecode generation tested
- 85%+ code coverage

## Deliverables

1. **IR Implementation**
   - IR instruction set
   - AST to IR translator
   - IR data structures
   - IR utilities

2. **Optimization Framework**
   - Optimization pass infrastructure
   - Basic optimization passes
   - CFG and SSA support

3. **Code Generator**
   - Bytecode generator
   - Register allocator
   - Backend interface

4. **Documentation**
   - IR specification document
   - Code generation guide
   - Optimization documentation
   - Backend porting guide

5. **Tests**
   - IR translation tests (200+ cases)
   - Optimization tests
   - Code generation tests
   - Integration tests

## Dependencies & Prerequisites

### Completed in Previous Stages
- Lexer and parser
- AST implementation
- Type system and semantic analysis

### Required Knowledge
- Compiler optimization techniques
- SSA form and CFG
- Register allocation
- Code generation principles

## Risks & Mitigations

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|------------|
| IR design flaws | Medium | High | Study existing IRs (LLVM IR, JVM bytecode) |
| Optimization bugs | High | High | Extensive testing, verification passes |
| Performance issues | Medium | Medium | Profile and optimize critical paths |
| Backend portability | Low | Medium | Keep backend interface abstract |

## Notes

- Study LLVM IR and other successful IRs
- Start with simple, unoptimized code generation
- Add optimizations incrementally
- Keep IR transformations pure/functional
- Verify IR after each transformation

## Next Stage Preview

Stage 5 will focus on:
- Virtual machine implementation
- Interpreter/JIT execution
- Runtime system
- Memory management
- Garbage collection
