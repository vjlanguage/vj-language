# VJ VM Architecture Analysis

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical supporting planning record.** This document preserves pre-C++20-convergence context and is not a current task-status, implementation-ownership, grammar-contract, product-priority, or release-scope authority. Use the current authoritative plans instead.

## Overview

This document analyzes the current VJ VM architecture to inform the C++ refactoring design decisions. The VM is currently implemented in ~10,000 lines of C code.

## Current Architecture Components

### 1. Value System (`include/vj/value.hpp`)

**Current Design:**
- Union-based value representation (`VjValue`)
  ```c
  typedef union {
      uint64_t bits;
      double as_double;
      VjObj* as_obj;
      VjString* as_str;
      VjArray* as_arr;
      VjFunction* as_func;
      VjClosure* as_closure;
      VjUpvalue* as_upvalue;
  } VjValue;
  ```
- Type tag encoded in upper 3 bits of `bits` field
- Payload in lower 48 bits (NaN-boxing)
- Separate struct types for each value kind

**Key Characteristics:**
- Union enables polymorphic values but requires runtime type checking
- No compile-time type safety
- Memory allocated manually or via GC
- Type information lost when value is popped from stack

**Issues:**
- Type mismatches can cause undefined behavior
- Hard to debug with union-based values
- No automatic memory management

### 2. Stack System (`include/vj/stack.hpp`)

**Current Design:**
- Separate value stack and call stack
  ```c
  typedef struct {
      VjValue* values;      // Operand/value stack
      VjValue* top;       // Pointer to next free slot
      size_t capacity;
      size_t count;
  } VjValueStack;
  ```
- Each call frame has its own local variables window
- Manual stack management with PUSH/POP macros
- Support for up to 256 values, 64 call frames

**Key Characteristics:**
- Array-based stack for values (operands and temporaries)
- Frame-based stack for call management
- Manual stack depth tracking
- No overflow protection for PUSH operations

**Issues:**
- Stack overflow possible with deep recursion
- Manual bounds checking required
- No automatic cleanup on frame pop

### 3. Bytecode System (`include/vj/bytecode.hpp`)

**Current Design:**
- 256 bytecodes organized by functional category
  - Stack operations (PUSH, POP, DUP, etc.)
  - Load operations (LOAD_LOCAL, LOAD_GLOBAL, etc.)
  - Store operations (STORE_LOCAL, STORE_GLOBAL)
  - Arithmetic (I_ADD, I_SUB, I_MUL, etc.)
  - Comparison (CMP_EQ, CMP_NE, etc.)
  - Control flow (JUMP, JUMP_IF)
  - Function calls (CALL, CALL_NATIVE, TAIL_CALL)
  - Object operations (O_NEW, O_GET, O_SET)
  - Array operations (A_NEW, A_GET, A_SET, A_LEN)
  - String operations (S_NEW, S_CONCAT)

**Key Characteristics:**
- Stack-based execution model (push before op, pop result after)
- Fixed 1MB bytecode module size
- Type indices for constants vs. values
- Explicit argument counts in CALL instructions
- Support for debug symbols and tracing

**Issues:**
- No type information in bytecode
- Requires interpreter switch-case dispatch
- Hard to add new bytecodes (modifies multiple files)

### 4. Memory Management (Current)

**Current Design:**
- Manual memory management in hot paths
- Garbage collection with mark-and-sweep algorithm
- Object allocation via `vj_object_new(size, field_count)`
- String interning for shared strings
- Reference counting not used

**Key Files:**
- `src/vm/memory.c` - Memory allocation and GC
- `src/vm/object.c` - Object operations
- `src/vm/string.c` - String operations

### 5. Native Functions (Current)

**Current Design:**
- Function registry (`VjNativeRegistry`)
- C function pointers with `VjNativeFn` signature
- Builtin functions in `vm_stdlib_*.c` files

**Key Characteristics:**
- Flat function registry (array of 256 entries)
- Builtins and user functions use same mechanism
- No function overloading
- Arity encoded in function metadata

### 6. Call Frames (Current)

**Current Design:**
- Frame structure (`VjCallFrame`)
  ```c
  typedef struct {
      VjClosure* closure;     // Function/closure being executed
      uint8_t* catch_ip;      // IP of catch handler
      uint8_t* finally_ip;   // IP of finally handler
      uint8_t* after_finally_ip; // IP to resume after finally
      VjValue** locals;       // Local variables array
      VjValue** upvalues;     // Captured variables (closed over)
      VjValue* return_base;   // Pointer to return value in caller's frame
      size_t call_frame_depth;   // Current recursion depth
      size_t locals_count;
      size_t upvalues_count;
      VjUpvalue** open_upvalues; // Linked list of open upvalues
  } VjCallFrame;
  ```

**Key Characteristics:**
- Linked list of frames (most recent on top)
- Upvalues stored in arrays (allows GC to find references)
- Manual frame allocation and deallocation
- Support for try-catch-finally blocks

## C++ Design Recommendations

### Value System

**Option A: std::variant-based**
```cpp
class VjValue {
private:
    std::variant<VjObj*, VjInt, VjString*, 
                    VjArray*, VjFunction*, VjClosure*, 
                    VjUpvalue*> value;
    
public:
    // Type-safe constructors
    explicit VjValue(VjObj* obj);
    explicit VjValue(int64_t i);
    explicit VjValue(double d);
    explicit VjValue(std::string_view);
    
    // Type-safe accessors
    template<typename T>
    T* as() const {
        if (std::holds_alternative<T>(value)) {
            return std::get<T>(value);
        }
        throw std::bad_variant_access();
    }
    
    // Convenience methods
    bool is_null() const;
    bool is_object() const;
    bool is_int() const;
    bool is_double() const;
    // ...
};
```

**Benefits:**
- Compile-time type checking
- No undefined behavior from wrong union access
- Better IDE support and autocomplete
- RAII-friendly for GC-managed objects

### Memory Management

**Option A: Smart Pointers with Reference Counting**
```cpp
template<typename T>
class unique_ptr {
private:
    T* ptr_;
    size_t ref_count_;
    
public:
    unique_ptr(T* ptr) : ptr_(ptr), ref_count_(1) {}
    
    ~unique_ptr() {
        if (--ref_count_ == 0) {
            delete ptr_;
        }
    }
    
    void reset() {
        if (ptr_ != nullptr) {
            *ptr_ = nullptr;
        }
    }
    
    T* get() const { return ptr_; }
    T* release() { 
        if (ptr_ != nullptr && --ref_count_ == 0) {
            delete ptr_;
            ptr_ = nullptr;
        }
    }
    
    T* operator->() const { return ptr_; }
};
```

**Benefits:**
- Deterministic cleanup (no GC pauses for smart pointers)
- Better control over memory lifetimes
- Still compatible with existing GC for large objects

### Bytecode Interpreter

**Option A: Virtual Dispatch with Jump Table**
```cpp
using OpcodeHandler = std::function<VjValue(VjVM&, VjValue&)>;

class VjBytecodeInterpreter {
private:
    std::array<OpcodeHandler, 256> handlers_;
    
public:
    VjBytecodeInterpreter() {
        // Register each opcode
        register_handler<BC_NOP>([](VjVM&, VjValue&) {
            [](auto& vm, auto& value) { return vj_value_null(); }
        });
        // ... more opcodes
    }
    
    VjResult interpret(VjVM& vm) {
        // Read opcode, get operands, dispatch
        uint8_t opcode = READ_BYTE();
        return handlers_[opcode](vm, /*operands...*/);
    }
};
```

**Benefits:**
- Predictable control flow (inline-friendly for compiler)
- Type-safe value handling
- Easy to add new opcodes
- No massive switch statement (256 function pointers)

## Migration Order Recommendation

### Recommended: Prototype-First Approach

**Phase 1 (1-2 weeks): Architecture Analysis** ← CURRENT TASK
**Phase 2 (2-3 weeks): Bytecode Interpreter Prototype**
  - Implement top 10 opcodes in C++
  - Create base VM class structure
  - Validate design decisions
  - Measure performance vs. C baseline

**Phase 3 (4-6 weeks): Continue with Prototype**
  - Implement remaining opcodes (based on prototype validation)
  - Optimize critical hot paths
  - Full integration testing

**Phase 4-6 (6-6 weeks): Full Implementation**
  - Complete all 256 opcodes
  - Port native functions
  - Comprehensive testing

**Rationale:** 
- Reduces risk by validating approach before full implementation
- Allows early detection of C++ design issues
- Provides measurable performance data to guide optimization decisions

## Risk Assessment

| Risk | Mitigation |
|-------|------------|
| C++ compilation breaks existing code | Keep C++ VM as separate executable with dual build |
| Performance regression | Benchmark each phase, use perf counters |
| Increased complexity | Start with simpler types, add features gradually |
| Longer timeline | Incremental migration allows shipping working features |

## Open Questions

1. Should the C++ VM run the same bytecode format, or can it use a more structured format?
2. Should we keep the C VM as a shared library, or statically link per application?
3. What's the performance target - parity with C implementation or measurable improvement?

**Current State:**
- Phase 1 (Architecture Analysis) - COMPLETED
- The project uses C++ for stdlib implementations with C API (C++ code calling C VjValue functions)
- No full C++ VM replacement currently in progress

**Build System:**
- Uses Zig build system with C++20 support for stdlib modules
- C++ stdlib files: vm_stdlib_math.cpp, vm_stdlib_string.cpp, vm_stdlib_array.cpp, vm_stdlib_time.cpp, vm_stdlib_json.cpp, vm_stdlib_io.cpp
- All files compile with `-std=c++20` and link to libc++

**Next Steps:**
- Decide on refactoring approach:
  1. Incremental C++ migration (gradually replace VM components)
  2. Parallel C++ VM (separate VM for comparison/performance)
  3. C++ stdlib expansion (continue current pattern)
- Set up proper C++ build targets if needed
- Implement Bytecode Interpreter in C++ (if chosen path)
4. Should we implement JIT compilation in C++ from the start, or add it later?
