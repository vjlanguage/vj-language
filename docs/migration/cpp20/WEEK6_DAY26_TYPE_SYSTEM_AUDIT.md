# Week 6, Day 26: Type System Audit & C++ Design Strategy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

**Date**: 2026-05-05  
**Status**: Architecture Planning Phase  
**Goal**: Deep understanding of VJ type system, plan C++20 migration strategy for semantic layer

---

## 1. Type System Overview (from type.h)

### TypeKind Enum (19 varieties)

```c
// Primitive types (6)
TYPE_VOID        // no value
TYPE_NULL        // null value
TYPE_BOOL        // true/false
TYPE_INT         // 64-bit signed integer
TYPE_FLOAT       // 64-bit floating point
TYPE_STRING      // UTF-8 string

// Compound types (7)
TYPE_ARRAY       // homogeneous collection
TYPE_FUNCTION    // callable
TYPE_STRUCT      // user-defined type
TYPE_INTERFACE   // abstract type (behavior spec)
TYPE_UNION       // sum type (A | B | C)
TYPE_POINTER     // raw pointer type (*T)
TYPE_REFERENCE   // safe reference (&T)

// Special types (6)
TYPE_ANY         // accepts any type (interop)
TYPE_NEVER       // function never returns
TYPE_UNKNOWN     // type not yet determined
TYPE_ERROR       // type error marker
TYPE_VAR         // type variable (for inference)
TYPE_ALIAS       // named reference to another type
```

### Core Data Structures

#### Type Structure (tagged union)
```c
struct Type {
    TypeKind kind;           // Tag (selector)
    uint32_t flags;          // TypeFlags (nullable, const, etc.)
    uint32_t id;             // Unique ID for interning
    
    union {                  // Tagged union payload
        TypeArray array;
        TypeFunction function;
        TypeStruct structure;
        TypeInterface interface_type;
        TypeUnion union_type;
        TypePointer pointer;
        TypeReference reference;
        TypeVar var;
        TypeAlias alias;
    } as;
};
```

**Key Property**: Type is **immutable** after creation. No direct mutation of `Type` after initialization.

#### TypeContext (Type Manager)
```c
struct TypeContext {
    Arena* arena;                       // Arena for allocations
    Type** types;                       // Registry of all types
    size_t type_count / type_capacity;  // Type registry size
    uint32_t next_type_id;              // Counter for type IDs
    uint32_t next_var_id;               // Counter for type var IDs
    
    // Cached primitives
    Type* type_void / type_bool / type_int / type_float / type_string;
    Type* type_any / type_never / type_unknown / type_error;
    
    // Generic instantiation cache
    TypeInstantiationCache* instantiation_cache;
    
    // Diagnostics
    struct { char message[512]; bool has_error; } last_constraint_error;
};
```

**Mutable State**: type_count, next_type_id, next_var_id, instantiation_cache, last_constraint_error

**Responsibility**: 
- Type creation (constructor functions)
- Type interning (ensures uniqueness)
- Generic instantiation caching

---

## 2. Type Checker System (from type_checker.h)

### TypeChecker Structure

```c
struct TypeChecker {
    TypeContext* types;                 // Type manager
    SymbolTable* symbols;               // Name resolution
    Arena* arena;                       // Allocations
    
    // Context stacks
    FunctionContext* current_function;  // Current function scope
    LoopContext* current_loop;          // Current loop scope
    GenericContext* current_generic;    // Current generic params
    
    // Error tracking
    TypeError* errors;                  // Error list (dynamic array)
    size_t error_count / error_capacity;
    
    // Performance caches
    TypeCacheEntry* type_cache;         // Type compatibility cache
    ExprCacheEntry* expr_cache;         // Expression type cache
    
    // Statistics
    size_t expressions_checked / statements_checked / declarations_checked;
    size_t literals_checked / type_errors / type_warnings;
    
    // Recursion protection
    int type_resolution_depth / max_type_resolution_depth;
    
    TypeCheckerStats perf_stats;
};
```

### Mutable State Identification

**HIGH MUTATION**:
- `errors[]` (dynamic growth)
- `error_count` / `error_capacity`
- `current_function` (stack operations)
- `current_loop` (stack operations)
- `current_generic` (stack operations)
- `type_cache[]` / `expr_cache[]` (cache updates)
- Statistics counters

**MODERATE MUTATION**:
- `type_resolution_depth` (recursion tracking)
- `perf_stats` (statistics update)

**READ-ONLY**:
- `types` (TypeContext), `symbols` (SymbolTable), `arena`

### Context Structures (Stack Nodes)

```c
struct FunctionContext {
    Type* return_type;              // Expected return type
    bool has_return;                // Has explicit return stmt
    bool all_paths_return;          // All code paths return
    const char* name;               // Function name
    struct FunctionContext* parent; // Stack link (intrusive list)
};

struct LoopContext {
    int depth;                      // Nesting depth
    bool has_break / has_return;    // Flow analysis
    struct LoopContext* parent;     // Stack link
};

struct GenericContext {
    const char** param_names;       // Type param names
    Type** param_types;             // Type vars for params
    Type** param_constraints;       // Constraints (nullable)
    size_t param_count;
    struct GenericContext* parent;  // Stack link
};
```

**Pattern**: Intrusive linked-list stacks for context management.

---

## 3. Mutable State Summary

### Error Handling
- **TypeError array**: Grows dynamically as errors discovered
- **Severity**: Could reach 100s in a large file with many errors
- **Current model**: Collect-all, report-all (not bail-fast)

### Context Stacks
- **Function stack**: Depth typically 1-5 (nested functions/lambdas)
- **Loop stack**: Depth typically 0-3 (nested loops)
- **Generic stack**: Depth typically 0-2 (nested generics)
- **Pattern**: Push-on-enter, pop-on-exit (LIFO)

### Caches
- **Type cache**: Stores results of type compatibility checks
  - Key: (type1_id, type2_id) pair
  - Value: bool (compatible or not)
  - Purpose: Avoid repeated expensive comparisons
- **Expression cache**: Memoizes type checking results for expressions
  - Key: ASTExpr* pointer (AST address)
  - Value: Type* (result type)
  - Purpose: Avoid re-checking same expression

### Statistics
- Counters only (size_t): no structural mutations
- Used for performance profiling, not control flow

---

## 4. C++20 Migration Strategy for Type System

### Option Analysis: VJType Memory Management

#### Option A: `std::unique_ptr<Type>` + Smart Pointers
```cpp
using TypeRef = std::unique_ptr<Type>;
// Each type owns its memory
// Pros: Clear ownership, automatic cleanup
// Cons: Type sharing/reuse requires std::move (complex)
//        Deep copies for generic instantiation (expensive)
```
**Verdict**: ❌ **NOT RECOMMENDED** — Type system needs sharing, not ownership transfer

#### Option B: `std::shared_ptr<Type>` + ABI stable C struct
```cpp
using TypeRef = std::shared_ptr<const Type>;
struct Type { ... };  // ABI-stable C layout
// Pros: Works with C code, explicit sharing
// Cons: ref-counting overhead, GC interaction complexity
```
**Verdict**: ⚠️ **POSSIBLE** — But heavy for performance-critical code

#### Option C: **Type Intern Table** (RECOMMENDED)
```cpp
class TypeInterner {
private:
    std::unordered_map<TypeSignature, Type*> types;
    Arena& arena;
    
public:
    Type* intern_primitive(TypeKind kind);
    Type* intern_function(Type* ret, const std::vector<Type*>& params);
    // ... other intern methods
    
    // Guarantee: same structural type → same pointer
};

// Client code:
using TypeRef = Type*;  // Non-owning pointer
```

**Why Intern Table?**
1. **Structural sharing**: Identical types share same `Type*`
2. **Pointer equality**: `a == b` (pointer) ⟺ types structurally equal
3. **ABI compatible**: Same C layout, works with C code
4. **Zero-cost abstraction**: No extra indirection vs. C version
5. **Fast lookup**: Hash table performance for type queries
6. **Arena allocation**: Types freed all-at-once with arena

**TypeInterner Interface** (C++ layer):
```cpp
namespace vj::types {

class TypeInterner {
public:
    TypeInterner(Arena& arena);
    ~TypeInterner();
    
    // Primitive types
    Type* primitive(TypeKind kind);  // TYPE_INT, TYPE_BOOL, etc.
    
    // Compound types
    Type* function(Type* ret, const std::vector<Type*>& params, bool variadic = false);
    Type* array(Type* elem, int64_t size);
    Type* struct_type(std::string_view name, const std::vector<TypeField>& fields);
    Type* union_type(const std::vector<Type*>& variants);
    Type* pointer(Type* pointee, bool mutable_);
    
    // Generic types + instantiation cache
    Type* instantiate_generic(Type* generic, const std::vector<Type*>& type_args);
    
    // C interop bridge
    extern "C" Type* type_intern_int(TypeInterner* self);
    extern "C" Type* type_intern_function_c(TypeInterner* self, ...);
};

}  // namespace vj::types
```

**Rationale**:
- ✅ ABI-stable (same Type layout as C)
- ✅ Zero-cost in release mode (hash table amortized O(1))
- ✅ Supports type equality as pointer equality
- ✅ Plays well with arena allocator
- ✅ Generic instantiation cache "for free" (intern table deduplicates)

---

## 5. TypeChecker C++20 Conversion Strategy

### Challenge: Mutable State Management
TypeChecker has **significant mutable state**:
- Dynamic error array
- Stack-based contexts
- Performance caches

### Proposed Approach: **Gradual Field Migration**

**Phase 1 (Week 6): ABI-Stable Wrapper**
- Keep C struct `TypeChecker` unchanged
- Create C++ wrapper `class TypeChecker { TypeChecker* impl; }`
- Migrate just the **public API** to C++

**Phase 2 (Week 7): Internal Refactoring**
- Migrate error handling: `TypeError[]` → `std::vector<TypeError>`
- Migrate context stacks: intrusive list → `std::stack<>` or custom stack

**Phase 3 (Week 8): Performance Optimization**
- Replace caches with C++ containers (`std::unordered_map`)
- Add thread-safety if needed (std::mutex)

### Week 6 Scope: ABI-Stable Strategy

**Retain C ABI for type.c/type_checker.c compatibility**:
```cpp
// include/vj/semantic/type.hpp
namespace vj::types {

// C++ view of C struct (same layout)
class Type { /* as before, wraps Type* from C */ };

// C++ intern table (standalone)
class TypeInterner {
    // implementation details
};

// Extern "C" bridge for .c code
extern "C" {
    Type* vj_type_intern_int(void);
    Type* vj_type_intern_function(Type* ret, Type** params, size_t count);
    // ... more C functions
}

}  // namespace vj::types
```

**build.zig strategy**:
```zig
if (cpp20_semantic) {
    exe.addCSourceFile(.{ .file = b.path("src/semantic/type.cpp") });
    exe.addCSourceFile(.{ .file = b.path("src/semantic/type_interop.cpp") });
    exe.linkSystemLibrary("c++");
} else {
    exe.addCSourceFile(.{ .file = b.path("src/semantic/type.c") });
}
```

---

## 6. Key Design Decisions Summary

| Aspect | Decision | Rationale |
|--------|----------|-----------|
| **Type representation** | ABI-stable C tagged-union | Works with both C and C++ |
| **Type identity** | Intern table + pointer equality | Zero-cost, type deduplication |
| **Memory management** | Arena allocation (TypeContext controls lifetime) | Batch deallocation, no fragmentation |
| **TypeChecker state** | Keep C ABI in Week 6, plan C++ migration for Week 7 | Minimize risk, phased approach |
| **Generic instantiation** | Built into TypeInterner cache | Deduplication for free |
| **Error collection** | Dynamic array (collect-all), not bail-fast | Comprehensive error reporting |

---

## 7. Implementation Checklist for Week 6 Days 27-30

### Day 27: Migrate type.c → type.cpp
- [ ] Create `include/vj/semantic/type.hpp` (C++ wrapper + TypeInterner)
- [ ] Copy `src/semantic/type.c` → `src/semantic/type.cpp`
- [ ] Apply C→C++ transforms (headers, nullptr, casts)
- [ ] Add `static_cast<Type*>` for malloc/calloc allocations
- [ ] Implement TypeInterner class (intern table)
- [ ] Create `src/semantic/type_interop.cpp` (C bridge)
- [ ] Wire build.zig for `cpp20_semantic` conditional
- [ ] Validation: `zig build -Dcpp20_parser=true` (ast module still works with .c type system)

### Day 28: Migrate type_infer.c + type_compat.c
- [ ] `src/semantic/type_infer.cpp` (1364 LOC)
  - Type unification state management
  - Constraint satisfaction checking
  - Type variable resolution
- [ ] `src/semantic/type_compat.cpp` (1284 LOC)
  - Type compatibility checking
  - Subtyping rules
  - Assignment compatibility
- [ ] Wire build.zig for both files
- [ ] Validation: all tests pass

### Day 29: Migrate type_checker.c (3940 LOC) - SPLIT
- [ ] Part 1: Core TypeChecker structure + expression checking
- [ ] Part 2: Statement + declaration checking
- [ ] Plan C++ TypeChecker wrapper for Week 7 (mutable state management)

### Day 30: Week 6 Validation + Documentation
- [ ] Full test suite (`zig build test -Dcpp20_parser=true`)
- [ ] No regression in type checking
- [ ] Type system audit documentation complete
- [ ] Commit: "feat(migration/w6): Type system migration to C++20 complete"

---

## 8. Risk Assessment

| Risk | Mitigation |
|------|-----------|
| **Type system is deeply used**: Affects every backend | ABI-stable → no downstream changes needed |
| **Type inference is complex**: Unification state heavy | Keep C ABI, defer C++ refactor to Week 7 |
| **Generic instantiation slow**: Large types library | Intern table deduplication included |
| **Error reporting important**: Need comprehensive errors | Retain dynamic error array from C |

---

## 9. Success Criteria

✅ **Day 26 (Today)**:
- Type system API fully understood
- C++ design decisions documented
- TypeInterner design finalized
- Week 6 task breakdown created

✅ **End of Week 6**:
- type.c / type_infer.c / type_compat.c migrated
- type_checker.c migrated (ABI-stable wrapper)
- Full test suite passes
- No performance regression
- Ready for Week 7: C++ TypeChecker refactoring

---

## References

- `include/vj/type.hpp` — Full type system API (1041 LOC)
- `include/vj/type_checker.hpp` — Type checker API (834 LOC)
- `src/semantic/type.c` — Type implementation (2096 LOC) [Week 6 Day 27]
- `src/semantic/type_infer.c` — Type inference (1364 LOC) [Week 6 Day 28]
- `src/semantic/type_compat.c` — Type compatibility (1284 LOC) [Week 6 Day 28]
- `src/semantic/type_checker.c` — Type checking (3940 LOC) [Week 6 Day 29]
