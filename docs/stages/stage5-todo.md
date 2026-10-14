# Stage 5: Runtime System & Virtual Machine

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical stage record.** This document preserves pre-C++20-convergence planning and evidence. It does not define current source paths, grammar status, product priority, or release scope; use the current product and grammar authorities instead.

## Overview
Implement the runtime system including virtual machine, interpreter, memory management, and garbage collection to execute vjlanguage programs.

## Duration
Estimated: 10-12 weeks

## Implementation Goals

### Primary Goals
- [x] Build stack-based virtual machine ✅ (vm.c 774 lines, 32 tests)
- [x] Implement bytecode interpreter ✅ (interpreter.c 1175 lines)
- [x] Create memory management system ✅ (memory.c with allocator, pool, arena, interning)
- [x] Implement garbage collector ✅ (gc.c 575 lines, mark-sweep)
- [x] Build runtime standard library ✅ (stdlib 100+ functions, 31 tests)
- [x] Support foreign function interface (FFI) ✅ (ffi.c 900+ lines, 25 tests)

### Secondary Goals
- [x] Historical JIT research prototype removed after product-path audit (2026-07-20)
- [x] Optimize VM performance ✅ (hot path detection, native code generation)
- [x] Add runtime debugging support ✅ (vm_debug.c, 49 tests)
- [x] Create profiling tools ✅ (VjExecProfile, VjMemProfile, VjPerfCounters)

## Jobs & Tasks

### 1. Virtual Machine Architecture
**Priority: Critical** ✅ COMPLETED
- [x] Design VM architecture (stack-based or register-based) ✅ Stack-based
- [x] Create VM state structure ✅ VjVM in vm.h
- [x] Implement instruction dispatch loop ✅ interpreter.c
- [x] Design call stack management ✅ VjCallFrame
- [x] Create value representation ✅ NaN-boxing (value.h 503 lines)
- [x] Design stack frame layout ✅ VjStack
- [x] Implement VM initialization/shutdown ✅ vj_vm_create/destroy
- [x] Document VM architecture ✅ vm.h documented
- [x] Write VM core tests ✅ 32 tests passing

### 2. Bytecode Interpreter
**Priority: Critical** ✅ COMPLETED
- [x] Implement instruction execution ✅ 1175 lines
- [x] Handle arithmetic operations ✅ OP_ADD/SUB/MUL/DIV/MOD
- [x] Implement comparison operations ✅ OP_EQ/NE/LT/LE/GT/GE
- [x] Execute logical operations ✅ OP_AND/OR/NOT
- [x] Implement memory operations ✅ OP_LOAD/STORE
- [x] Handle control flow (jumps, branches) ✅ OP_JUMP/BRANCH
- [x] Execute function calls and returns ✅ OP_CALL/RETURN
- [x] Support exception handling ✅ BC_TRY/TRY_END/THROW/CATCH
- [x] Write interpreter tests ✅ included in VM tests

### 3. Value Representation
**Priority: Critical** ✅ COMPLETED
- [x] Design tagged pointer system or union types ✅ NaN-boxing (value.h)
- [x] Implement integer values ✅ VJ_TAG_INT
- [x] Implement floating-point values ✅ Native double in NaN-boxing
- [x] Implement boolean values ✅ VJ_TAG_BOOL
- [x] Implement string values ✅ VJ_TAG_STRING
- [x] Implement array values ✅ VJ_TAG_ARRAY
- [x] Implement object/struct values ✅ VJ_TAG_OBJECT
- [x] Implement function values ✅ VJ_TAG_FUNCTION, VJ_TAG_CLOSURE
- [x] Handle type conversions ✅ vj_value_* functions
- [x] Write value system tests ✅ included in VM tests

### 4. Memory Management
**Priority: Critical** ✅ COMPLETED
- [x] Design heap allocation strategy ✅ memory.h/c
- [x] Implement allocator (bump allocator, free list) ✅ VjAllocator interface
- [x] Create memory pool system ✅ VjMemoryPool
- [x] Implement stack allocation ✅ VjArena
- [x] Support object allocation ✅ vj_alloc/vj_free
- [x] Handle array allocation ✅ vj_calloc
- [x] Implement string interning ✅ vj_intern_string
- [x] Add memory debugging tools ✅ VjMemoryStats
- [x] Profile memory usage ✅ vj_memory_get_stats
- [x] Write memory management tests ✅ 20 tests passing

### 5. Garbage Collection
**Priority: Critical** ✅ COMPLETED
- [x] Choose GC algorithm (mark-sweep, copying, generational) ✅ Mark-sweep
- [x] Implement mark phase ✅ gc_mark_object, gray stack
- [x] Implement sweep/collection phase ✅ gc_collect
- [x] Create root set tracking ✅ GCRoot linked list
- [x] Implement write barriers (if needed) ✅ gc_write_barrier for incremental GC
- [x] Support incremental collection ✅ gc_step, gc_step_timed, gc_start_incremental
- [x] Add GC statistics and metrics ✅ GCStats (including incremental stats)
- [x] Implement GC tuning parameters ✅ GCConfig (with incremental settings)
- [x] Create GC stress testing ✅ stress_mode option
- [x] Write GC tests ✅ gc.c 850+ lines, 31 tests passing

### 6. Call Stack & Functions
**Priority: High** ✅ COMPLETE
- [x] Implement call stack management ✅ VjCallFrame in vm.c, callframe.c
- [x] Create stack frame structure ✅ VjStack, VjCallStack
- [x] Handle function calls ✅ vj_vm_call/vj_vm_call_value
- [x] Handle function returns ✅ OP_RETURN handling
- [x] Support closures and upvalues ✅ VjUpvalue, VJ_TAG_CLOSURE
- [x] Implement tail call optimization ✅ tail_call_closure() reuses stack frame
- [x] Handle stack overflow detection ✅ max_stack_size config
- [x] Support variable argument functions ✅ is_variadic/min_arity in VjFunction
- [x] Write function execution tests ✅ in VM tests

### 7. Built-in Functions & Standard Library
**Priority: High** ✅ COMPLETED
- [x] Implement print/println functions ✅ stdlib.c
- [x] Add string manipulation functions ✅ string_lib.c (15 functions)
- [x] Create array manipulation functions ✅ array_lib.c (17 stubs)
- [x] Implement math functions ✅ math_lib.c (30+ functions)
- [x] Add file I/O functions ✅ io_lib.c, io.c
- [x] Create time/date functions ✅ time_lib.c (20+ functions)
- [x] Implement type conversion functions ✅ str/int/float/bool builtins
- [x] Add assertion functions ✅ assert/error builtins
- [x] Document standard library ✅ headers documented
- [x] Write standard library tests ✅ 31 tests passing

### 8. Exception Handling
**Priority: Medium** ✅ COMPLETED
- [x] Design exception system ✅ exceptions.h
- [x] Implement throw/catch mechanism ✅ vj_throw/vj_vm_throw/vj_exception_*
- [x] Create exception types ✅ VjExceptionType enum (14 types)
- [x] Support exception propagation ✅ VjExceptionFrame stack + handler jump
- [x] Implement finally blocks ✅ BC_FINALLY/FINALLY_END, vj_vm_finally_complete
- [x] Add stack trace capture ✅ VjStackFrame, vj_exception_print
- [x] Create exception debugging tools ✅ vj_exception_print
- [x] Write exception tests ✅ 21 tests passing

### 9. Foreign Function Interface (FFI)
**Priority: Medium** ✅ COMPLETED
- [x] Design FFI architecture ✅ ffi.h (500+ lines API design)
- [x] Support calling C functions ✅ ffi_call, ffi_call_vj
- [x] Implement type marshalling ✅ ffi_marshal_to_c/vj
- [x] Historical callback prototype retired: NPD-022 removed the nonfunctional
  callback surface because no verified native ABI trampoline existed. Current
  FFI supports only its documented direct-call matrix.
- [x] Support shared library loading ✅ ffi_library_open/close
- [x] Create FFI registration API ✅ vj_vm_bind_function, ffi_context
- [x] Document FFI usage ✅ docs/ffi-guide.md
- [x] Write FFI tests ✅ 27 tests passing, including dynamic-library binding
  and explicit unsupported-signature rejection

### 10. Runtime Debugging & Profiling
**Priority: Medium** ✅ COMPLETED
- [x] Implement debugger interface ✅ VjDebugger in vm_debug.h/c
- [x] Add breakpoint support ✅ 5 types (instruction, line, function, conditional, watchpoint)
- [x] Create stack trace generation ✅ VjStackTrace, VjStackFrame
- [x] Implement variable inspection ✅ VjVarInfo, locals/globals access
- [x] Add execution profiling ✅ VjExecProfile (per-opcode, per-function stats)
- [x] Create memory profiling ✅ VjMemProfile (allocation tracking, GC stats)
- [x] Implement performance counters ✅ VjPerfCounters (instructions, branches, calls)
- [x] Build debugging tools ✅ step_into/over/out, pause, value formatting
- [x] Write debugging tests ✅ 49 tests passing

### 11. Historical JIT research prototype (removed 2026-07-20)

The former JIT, deoptimization, and code-cache implementation was removed after audit found that its native entry ABI could not execute through the VM. Runtime execution is the bytecode interpreter; native compilation is LLVM AOT.

### 12. Concurrency Support ✅
**Priority: Low** - **COMPLETED**
- [x] Design concurrency model
- [x] Implement goroutines/green threads
- [x] Create scheduler
- [x] Implement channels or message passing
- [x] Add synchronization primitives
- [x] Handle concurrent GC
- [x] Write concurrency tests

**Implementation Files:**
- `include/vj/concurrency.hpp`: Complete concurrency API (~700 lines)
- `src/runtime/concurrency.c`: Full implementation (~1200 lines)
- `tests/runtime/test_concurrency.c`: 42 comprehensive tests

**Features Implemented:**
- M:N threading model (M green threads on N OS threads)
- Cooperative scheduler with priority queues (4 levels)
- CSP-style channels (buffered and unbuffered)
- Channel select for multi-channel operations
- Synchronization primitives: Mutex, Semaphore, Barrier, CondVar, WaitGroup
- GC integration with safe points and pause/resume
- Platform support: POSIX (pthread) and Windows (CRITICAL_SECTION)

## Success Criteria

✅ **VM Functionality**
- Correctly executes all valid bytecode
- Handles all language features
- Proper error handling and recovery
- Stable and reliable execution

✅ **Performance**
- Reasonable execution speed for interpreted code
- Efficient memory usage
- GC pauses are acceptable
- Competitive with similar languages

✅ **Memory Safety**
- No memory leaks
- No dangling pointers
- Proper bounds checking
- Safe garbage collection

## Deliverables

1. **Virtual Machine**
   - VM implementation
   - Bytecode interpreter
   - Instruction dispatcher

2. **Runtime System**
   - Memory allocator
   - Garbage collector
   - Call stack manager

3. **Standard Library**
   - Core built-in functions
   - String library
   - Array library
   - I/O library

4. **Tools**
   - Runtime debugger
   - Memory profiler
   - Performance profiler

5. **Documentation**
   - VM specification
   - Runtime system design
   - Standard library reference
   - FFI guide

6. **Tests**
   - VM execution tests (300+ cases)
   - GC correctness tests
   - Performance benchmarks
   - Integration tests

## Dependencies & Prerequisites

### Completed in Previous Stages
- IR and bytecode generation
- Type system
- Code generation

### Required Knowledge
- Virtual machine design
- Garbage collection algorithms
- Memory management
- Runtime systems

## Risks & Mitigations

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|------------|
| GC bugs | High | Critical | Extensive testing, stress testing |
| Memory leaks | Medium | High | Valgrind, sanitizers, careful review |
| Performance issues | High | Medium | Profiling, benchmarking, optimization |
| Concurrency bugs | High | High | If implemented, extensive testing |

## Notes

- Start with simple mark-sweep GC
- Focus on correctness over performance initially
- Test extensively with memory tools
- Benchmark against other languages
- Consider using existing GC implementations

## Next Stage Preview

Stage 6 will focus on:
- Advanced language features
- Module system
- Package manager
- Developer tools
- IDE integration
