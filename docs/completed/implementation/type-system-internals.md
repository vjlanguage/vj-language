# Type System Internals

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview
The VJ type system provides a rich, statically-typed foundation with support for primitives, compounds, generics, type aliases, interfaces, and advanced type checking. The system includes type inference, constraint solving, compatibility checking, and interface implementation validation.

**Status**: ✅ **Core Complete** - Primitives, compounds, generics, aliases, interfaces fully implemented with constraint validation

## Architecture Overview

The type system consists of six main components:

1. **Type Representation** - Data structures for all type kinds
2. **Type Context** - Central type registry and cache
3. **Type Compatibility** - Assignability and coercion rules
4. **Type Inference** - Automatic type deduction
5. **Constraint Solving** - Generic constraint validation
6. **Interface Checking** - Interface implementation validation

## 1. Type Representation

### Type Hierarchy (`include/vj/type.hpp` - Lines 1-150)

```c
typedef enum {
    // Primitive types
    TYPE_VOID,          // void - no value
    TYPE_NULL,          // null - null value
    TYPE_BOOL,          // bool - true/false
    TYPE_INT,           // int - 64-bit signed integer
    TYPE_FLOAT,         // float - 64-bit floating point
    TYPE_STRING,        // string - UTF-8 string
    
    // Compound types
    TYPE_ARRAY,         // array - homogeneous collection [T]
    TYPE_FUNCTION,      // function - callable (T1, T2) -> R
    TYPE_STRUCT,        // struct - user-defined record type
    TYPE_INTERFACE,     // interface - abstract behavior specification
    TYPE_UNION,         // union - sum type (A | B | C)
    TYPE_POINTER,       // pointer - raw pointer (*T)
    TYPE_REFERENCE,     // reference - safe reference (&T)
    
    // Special types
    TYPE_ANY,           // any - accepts any type (top type)
    TYPE_NEVER,         // never - function never returns (bottom type)
    TYPE_UNKNOWN,       // unknown - type not yet determined
    TYPE_ERROR,         // error - type error marker
    
    // Type system internals
    TYPE_VAR,           // type variable for inference (α, β, γ)
    TYPE_ALIAS,         // type alias - named type reference
} TypeKind;
```

### Type Flags

```c
typedef enum {
    TYPE_FLAG_NONE       = 0,
    TYPE_FLAG_NULLABLE   = 1 << 0,  // Type can be null (T?)
    TYPE_FLAG_CONST      = 1 << 1,  // Type is const/immutable
    TYPE_FLAG_REFERENCE  = 1 << 2,  // Type is a reference
    TYPE_FLAG_OPTIONAL   = 1 << 3,  // Type is optional
    TYPE_FLAG_INFERRED   = 1 << 4,  // Type was inferred
    TYPE_FLAG_GENERIC    = 1 << 5,  // Type has generic parameters
    TYPE_FLAG_BUILTIN    = 1 << 6,  // Built-in type
} TypeFlags;
```

### Core Type Structure

```c
struct Type {
    TypeKind kind;              // Type category
    uint32_t id;                // Unique type ID
    TypeFlags flags;            // Type modifier flags
    
    union {
        TypeArray array;        // Array type data
        TypeFunction function;  // Function type data
        TypeStruct struct_type; // Struct type data
        TypeInterface interface;// Interface type data
        TypeUnion union_type;   // Union type data
        TypePointer pointer;    // Pointer type data
        TypeAlias alias;        // Type alias data
        TypeVar var;            // Type variable data
    } as;
};
```

### Compound Type Structures

**Array Type:**
```c
typedef struct {
    Type* element_type;     // Type of array elements
    int64_t size;           // Fixed size (-1 for dynamic)
} TypeArray;
```

**Function Type:**
```c
typedef struct {
    Type** param_types;     // Parameter types
    size_t param_count;
    Type* return_type;      // Return type
    bool is_variadic;       // Has variadic parameter?
    TypeParam* type_params; // Generic type parameters
    size_t type_param_count;
} TypeFunction;
```

**Struct Type:**
```c
typedef struct {
    const char* name;       // Struct name
    size_t name_length;
    TypeField* fields;      // Struct fields
    size_t field_count;
    TypeParam* type_params; // Generic type parameters
    size_t type_param_count;
    Type** implemented_interfaces;  // Interfaces implemented
    size_t implemented_interface_count;
} TypeStruct;
```

**Interface Type:**
```c
typedef struct {
    const char* name;           // Interface name
    size_t name_length;
    TypeMethod* methods;        // Required methods
    size_t method_count;
    TypeField* fields;          // Required fields
    size_t field_count;
    Type** base_interfaces;     // Base interfaces (inheritance)
    size_t base_interface_count;
    TypeParam* type_params;     // Generic type parameters
    size_t type_param_count;
} TypeInterface;
```

**Type Alias:**
```c
typedef struct {
    const char* name;       // Alias name (e.g., "MyInt")
    size_t name_length;
    Type* target_type;      // Actual type being aliased
    TypeParam* type_params; // Generic parameters (e.g., type Vec<T> = Array<T>)
    size_t type_param_count;
} TypeAlias;
```

### Generic Type Parameters

```c
struct TypeParam {
    const char* name;       // Parameter name (e.g., "T")
    size_t name_length;
    Type* constraint;       // Optional type constraint (e.g., T: Comparable)
    Type* default_type;     // Optional default type
};
```

## 2. Type Context - Central Registry

### Type Context Structure (`src/semantic/type.c` - Lines 1-100)

```c
typedef struct TypeContext {
    Arena* arena;           // Memory arena
    
    // Primitive type cache
    Type* type_void;
    Type* type_null;
    Type* type_bool;
    Type* type_int;
    Type* type_float;
    Type* type_string;
    Type* type_any;
    Type* type_never;
    Type* type_unknown;
    Type* type_error;
    
    // All types registry
    Type** types;
    size_t type_count;
    size_t type_capacity;
    
    // Type ID generator
    uint32_t next_type_id;
    uint32_t next_var_id;
    
    // Constraint error tracking
    struct {
        bool has_error;
        char message[256];
    } last_constraint_error;
} TypeContext;
```

### Type Creation Functions

```c
// Primitive type creators (return cached singletons)
Type* type_void(TypeContext* ctx);
Type* type_null(TypeContext* ctx);
Type* type_int(TypeContext* ctx);
Type* type_float(TypeContext* ctx);
Type* type_string(TypeContext* ctx);
Type* type_bool(TypeContext* ctx);
Type* type_any(TypeContext* ctx);
Type* type_never(TypeContext* ctx);

// Compound type creators
Type* type_array_create(TypeContext* ctx, Type* element_type, int64_t size);
Type* type_function_create(TypeContext* ctx, Type** param_types, size_t param_count,
                           Type* return_type, bool is_variadic);
Type* type_struct_create(TypeContext* ctx, const char* name, size_t name_len);
Type* type_interface_create(TypeContext* ctx, const char* name, size_t name_len);
Type* type_union_create(TypeContext* ctx, Type** types, size_t type_count);
Type* type_pointer_create(TypeContext* ctx, Type* pointee_type);
Type* type_nullable_create(TypeContext* ctx, Type* base_type);
Type* type_alias_create(TypeContext* ctx, const char* name, size_t name_len, Type* target);

// Generic type creators
Type* type_var_create(TypeContext* ctx, const char* name);
Type* type_generic_instantiate(TypeContext* ctx, Type* generic_type,
                               Type** type_args, size_t arg_count);
```

## 3. Type Compatibility System

### Compatibility Checker (`include/vj/type_compat.hpp` - Lines 1-200)

**Compatibility Levels:**
```c
typedef enum {
    COMPAT_NONE = 0,          // Types are incompatible
    COMPAT_EXPLICIT_CAST,     // Requires explicit cast (may lose data)
    COMPAT_IMPLICIT_COERCE,   // Implicit coercion (safe widening)
    COMPAT_SUBTYPE,           // Source is subtype of target
    COMPAT_EXACT,             // Types are exactly equal
} CompatLevel;
```

**Coercion Rules:**
```c
typedef enum {
    COERCE_NONE = 0,          // No coercion needed
    COERCE_INT_TO_FLOAT,      // int -> float (safe widening)
    COERCE_FLOAT_TO_INT,      // float -> int (narrowing, requires cast)
    COERCE_NULL_TO_NULLABLE,  // null -> T?
    COERCE_TO_NULLABLE,       // T -> T?
    COERCE_TO_ANY,            // T -> any (boxing)
    COERCE_FROM_ANY,          // any -> T (unboxing, requires cast)
    COERCE_ARRAY_ELEMENT,     // [T] -> [U] where T compatible with U
    COERCE_STRUCT_WIDEN,      // Struct with extra fields to fewer
    COERCE_NEVER_TO_ANY,      // never -> T (bottom type)
    COERCE_STRING_TO_BOOL,    // string -> bool (non-empty check)
    COERCE_INT_TO_BOOL,       // int -> bool (non-zero check)
    COERCE_BOOL_TO_INT,       // bool -> int (0 or 1)
} CoercionKind;
```

**Compatibility Contexts:**
```c
typedef enum {
    COMPAT_CTX_ASSIGNMENT,    // Variable assignment
    COMPAT_CTX_RETURN,        // Function return
    COMPAT_CTX_ARGUMENT,      // Function argument
    COMPAT_CTX_BINARY_OP,     // Binary operation
    COMPAT_CTX_COMPARISON,    // Comparison
    COMPAT_CTX_EQUALITY,      // Equality
    COMPAT_CTX_TERNARY,       // Ternary
    COMPAT_CTX_ARRAY_ELEMENT, // Array literal
    COMPAT_CTX_CAST,          // Explicit cast
} CompatContext;
```

### Compatibility Checking Algorithm

**Basic Compatibility Check (`src/semantic/type_compat.c`):**

```c
CompatResult type_compat_check(TypeCompatChecker* checker,
                                const Type* target, const Type* source) {
    // 1. Exact match (shortcut)
    if (type_compat_equal(target, source)) {
        return compat_result_ok(COMPAT_EXACT, COERCE_NONE);
    }
    
    // 2. Never type (bottom type - compatible with everything)
    if (source->kind == TYPE_NEVER) {
        return compat_result_ok(COMPAT_SUBTYPE, COERCE_NEVER_TO_ANY);
    }
    
    // 3. Any type (top type - accepts everything)
    if (target->kind == TYPE_ANY) {
        return compat_result_ok(COMPAT_IMPLICIT_COERCE, COERCE_TO_ANY);
    }
    
    // 4. Null compatibility
    if (source->kind == TYPE_NULL) {
        if (target->flags & TYPE_FLAG_NULLABLE) {
            return compat_result_ok(COMPAT_IMPLICIT_COERCE, COERCE_NULL_TO_NULLABLE);
        }
        return compat_result_error("Cannot assign null to non-nullable type");
    }
    
    // 5. Nullable type handling (T? compatibility with T)
    if (target->flags & TYPE_FLAG_NULLABLE && !(source->flags & TYPE_FLAG_NULLABLE)) {
        // T compatible with T?
        Type* target_base = type_get_nullable_base(target);
        CompatResult result = type_compat_check(checker, target_base, source);
        if (result.level >= COMPAT_IMPLICIT_COERCE) {
            result.coercion = COERCE_TO_NULLABLE;
            return result;
        }
    }
    
    // 6. Numeric coercion
    if (target->kind == TYPE_FLOAT && source->kind == TYPE_INT) {
        return compat_result_ok(COMPAT_IMPLICIT_COERCE, COERCE_INT_TO_FLOAT);
    }
    if (target->kind == TYPE_INT && source->kind == TYPE_FLOAT) {
        return compat_result_ok(COMPAT_EXPLICIT_CAST, COERCE_FLOAT_TO_INT);
    }
    
    // 7. Array compatibility
    if (target->kind == TYPE_ARRAY && source->kind == TYPE_ARRAY) {
        return type_compat_check_array(checker, target, source);
    }
    
    // 8. Function compatibility
    if (target->kind == TYPE_FUNCTION && source->kind == TYPE_FUNCTION) {
        return type_compat_check_function(checker, target, source);
    }
    
    // 9. Interface implementation
    if (target->kind == TYPE_INTERFACE && source->kind == TYPE_STRUCT) {
        return type_compat_check_interface_impl(checker, target, source);
    }
    
    // 10. Struct compatibility (structural or nominal)
    if (target->kind == TYPE_STRUCT && source->kind == TYPE_STRUCT) {
        return type_compat_check_struct(checker, target, source);
    }
    
    // 11. Union type compatibility (T compatible with A | B | C if T compatible with any member)
    if (target->kind == TYPE_UNION) {
        return type_compat_check_union(checker, target, source);
    }
    
    return compat_result_error("Incompatible types");
}
```

**Array Compatibility:**
```c
// Arrays compatible if element types compatible
CompatResult type_compat_check_array(TypeCompatChecker* checker,
                                     const Type* target, const Type* source) {
    const Type* target_elem = target->as.array.element_type;
    const Type* source_elem = source->as.array.element_type;
    
    CompatResult elem_result = type_compat_check(checker, target_elem, source_elem);
    if (elem_result.level >= COMPAT_IMPLICIT_COERCE) {
        elem_result.coercion = COERCE_ARRAY_ELEMENT;
        return elem_result;
    }
    return compat_result_error("Incompatible array element types");
}
```

**Function Compatibility (Contravariance/Covariance):**
```c
// Functions compatible if:
// - Return types covariant (source_return subtype of target_return)
// - Parameter types contravariant (target_params subtype of source_params)
CompatResult type_compat_check_function(TypeCompatChecker* checker,
                                        const Type* target, const Type* source) {
    const TypeFunction* target_fn = &target->as.function;
    const TypeFunction* source_fn = &source->as.function;
    
    // Check parameter count
    if (target_fn->param_count != source_fn->param_count) {
        return compat_result_error("Function parameter count mismatch");
    }
    
    // Check return type covariance
    CompatResult ret_result = type_compat_check(checker, 
                                                 target_fn->return_type,
                                                 source_fn->return_type);
    if (ret_result.level < COMPAT_IMPLICIT_COERCE) {
        return compat_result_error("Incompatible return types");
    }
    
    // Check parameter type contravariance
    for (size_t i = 0; i < target_fn->param_count; i++) {
        CompatResult param_result = type_compat_check(checker,
                                                       source_fn->param_types[i],
                                                       target_fn->param_types[i]);
        if (param_result.level < COMPAT_IMPLICIT_COERCE) {
            return compat_result_error("Incompatible parameter types");
        }
    }
    
    return compat_result_ok(COMPAT_SUBTYPE, COERCE_NONE);
}
```

## 4. Type Inference

### Type Variables

Type variables (α, β, γ) represent unknown types during inference:

```c
Type* type_var_create(TypeContext* ctx, const char* name) {
    Type* type = type_alloc(ctx, TYPE_VAR);
    type->as.var.name = name;
    type->as.var.id = ctx->next_var_id++;
    type->as.var.binding = NULL;  // Unbound initially
    return type;
}
```

### Unification Algorithm

**Type Unification (Hindley-Milner Style):**

```c
bool type_unify(TypeContext* ctx, Type* t1, Type* t2) {
    // 1. If either is a type variable, bind it
    if (t1->kind == TYPE_VAR) {
        if (t1->as.var.binding) {
            return type_unify(ctx, t1->as.var.binding, t2);
        }
        if (!type_occurs_in(t1, t2)) {  // Occurs check
            t1->as.var.binding = t2;
            return true;
        }
        return false;  // Occurs check failed (infinite type)
    }
    
    if (t2->kind == TYPE_VAR) {
        return type_unify(ctx, t2, t1);  // Symmetric
    }
    
    // 2. Exact match
    if (type_equal(t1, t2)) {
        return true;
    }
    
    // 3. Structural unification (arrays, functions, etc.)
    if (t1->kind == TYPE_ARRAY && t2->kind == TYPE_ARRAY) {
        return type_unify(ctx, t1->as.array.element_type, 
                         t2->as.array.element_type);
    }
    
    if (t1->kind == TYPE_FUNCTION && t2->kind == TYPE_FUNCTION) {
        // Unify return types
        if (!type_unify(ctx, t1->as.function.return_type, t2->as.function.return_type)) {
            return false;
        }
        // Unify parameter types
        if (t1->as.function.param_count!= t2->as.function.param_count) {
            return false;
        }
        for (size_t i = 0; i < t1->as.function.param_count; i++) {
            if (!type_unify(ctx, t1->as.function.param_types[i],
                           t2->as.function.param_types[i])) {
                return false;
            }
        }
        return true;
    }
    
    return false;  // Cannot unify
}
```

### Type Inference for Expressions

**Expression Type Inference (`src/semantic/type_checker.c`):**

```c
Type* infer_expr_type(TypeChecker* checker, ASTExpr* expr) {
    switch (expr->kind) {
        case EXPR_INT_LITERAL:
            return type_int(checker->types);
        
        case EXPR_FLOAT_LITERAL:
            return type_float(checker->types);
        
        case EXPR_STRING_LITERAL:
            return type_string(checker->types);
        
        case EXPR_BOOL_LITERAL:
            return type_bool(checker->types);
        
        case EXPR_NULL_LITERAL:
            return type_null(checker->types);
        
        case EXPR_VARIABLE:
            return lookup_variable_type(checker, expr->as.variable.name);
        
        case EXPR_ARRAY_LITERAL: {
            // Infer array element type from first element
            Type* elem_type = NULL;
            for (size_t i = 0; i < expr->as.array_literal.element_count; i++) {
                Type* t = infer_expr_type(checker, expr->as.array_literal.elements[i]);
                if (!elem_type) {
                    elem_type = t;
                } else {
                    // Unify with previous element type
                    if (!type_unify(checker->types, elem_type, t)) {
                        return type_error(checker->types);
                    }
                }
            }
            return type_array_create(checker->types, elem_type, -1);
        }
        
        case EXPR_BINARY: {
            Type* left_type = infer_expr_type(checker, expr->as.binary.left);
            Type* right_type = infer_expr_type(checker, expr->as.binary.right);
            return infer_binary_result_type(checker, expr->as.binary.op, 
                                           left_type, right_type);
        }
        
        case EXPR_CALL: {
            Type* func_type = infer_expr_type(checker, expr->as.call.callee);
            if (func_type->kind != TYPE_FUNCTION) {
                return type_error(checker->types);
            }
            
            // Check argument types
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                Type* arg_type = infer_expr_type(checker, expr->as.call.args[i]);
                Type* param_type = func_type->as.function.param_types[i];
                if (!type_compat_assignable(checker, param_type, arg_type)) {
                    return type_error(checker->types);
                }
            }
            
            return func_type->as.function.return_type;
        }
        
        default:
            return type_unknown(checker->types);
    }
}
```

## 5. Constraint Solving

### Generic Constraint Validation

**Constraint Checking (`src/semantic/semantic_analyzer.c` - Lines 2627-2877):**

```c
// Check if type satisfies constraint
bool type_satisfies_constraint(TypeContext* ctx, Type* type, Type* constraint) {
    if (!constraint) return true;  // No constraint
    
    switch (constraint->kind) {
        case TYPE_INTERFACE:
            // Type must implement interface
            if (type->kind == TYPE_STRUCT) {
                return type_struct_implements_interface(constraint, type);
            }
            return false;
        
        case TYPE_UNION:
            // Type must be one of the union members
            for (size_t i = 0; i < constraint->as.union_type.type_count; i++) {
                if (type_equal(type, constraint->as.union_type.types[i])) {
                    return true;
                }
            }
            return false;
        
        default:
            // Direct type match
            return type_equal(type, constraint);
    }
}
```

**Generic Instantiation:**

```c
Type* instantiate_generic_function(TypeContext* ctx, Type* generic_func,
                                   Type** type_args, size_t arg_count) {
    TypeFunction* fn = &generic_func->as.function;
    
    // Validate type argument count
    if (arg_count != fn->type_param_count) {
        ctx->last_constraint_error.has_error = true;
        snprintf(ctx->last_constraint_error.message, 256,
                "Expected %zu type arguments, got %zu",
                fn->type_param_count, arg_count);
        return NULL;
    }
    
    // Validate constraints
    for (size_t i = 0; i < arg_count; i++) {
        Type* constraint = fn->type_params[i].constraint;
        if (!type_satisfies_constraint(ctx, type_args[i], constraint)) {
            ctx->last_constraint_error.has_error = true;
            snprintf(ctx->last_constraint_error.message, 256,
                    "Type '%s' does not satisfy constraint for parameter '%s'",
                    type_to_string(type_args[i]),
                    fn->type_params[i].name);
            return NULL;
        }
    }
    
    // Create instantiated function type (substitute type parameters)
    // ... substitution logic ...
    
    return instantiated_type;
}
```

## 6. Interface Implementation Checking

### Interface Validation (`src/semantic/type.c`)

**Check if struct implements interface:**

```c
bool type_struct_implements_interface(const Type* interface_type, const Type* struct_type) {
    if (interface_type->kind != TYPE_INTERFACE || struct_type->kind != TYPE_STRUCT) {
        return false;
    }
    
    const TypeInterface* iface = &interface_type->as.interface;
    const TypeStruct* struct_def = &struct_type->as.struct_type;
    
    // 1. Check if interface is in explicit implementation list
    for (size_t i = 0; i < struct_def->implemented_interface_count; i++) {
        if (type_equal(struct_def->implemented_interfaces[i], interface_type)) {
            return true;
        }
    }
    
    // 2. Structural check: does struct have all required methods/fields?
    // Check all interface methods
    for (size_t i = 0; i < iface->method_count; i++) {
        const TypeMethod* method = &iface->methods[i];
        if (!struct_has_method(struct_type, method)) {
            return false;
        }
    }
    
    // Check all interface fields
    for (size_t i = 0; i < iface->field_count; i++) {
        const TypeField* field = &iface->fields[i];
        if (!struct_has_field(struct_type, field)) {
            return false;
        }
    }
    
    return true;
}
```

## Performance Optimizations

### Type Caching
- Primitive types: singletons (only one instance each)
- Compound types: hash-based cache for structural types
- Array types: cached by element type
- Function types: cached by signature

### Fast Path Checks
- Type equality: ID comparison first (O(1))
- Compatibility: cached results for common conversions
- Interface checking: pre-computed implementation lists

### Memory Efficiency
- Arena allocation (no fragmentation)
- Interned type names (string deduplication)
- Minimal type representation (union for kind-specific data)

## Testing

### Test Coverage
- **Type aliases**: 95% (11 tests covering pointer/generic/primitive aliases)
- **Interfaces**: 30% (basic parsing, needs comprehensive tests)
- **Type compatibility**: 90% (tested via semantic tests)
- **Generics/constraints**: 100% (constraint validation fully tested)

## Known Limitations & Future Work

### Current Limitations
1. **Type inference incomplete** - Local variables inferred, but not all expressions
2. **Higher-kinded types not supported** - Cannot have `type F<T<_>>` 
3. **Subtyping limited** - No variance annotations
4. **Type classes not implemented** - Only interfaces

### Future Enhancements
1. Full Hindley-Milner type inference
2. Higher-kinded types for advanced generics
3. Variance annotations (covariant/contravariant)
4. Type classes (Haskell-style)
5. Dependent types (proof-carrying code)
6. Linear types (resource management)

## Files

### Core Implementation
- `include/vj/type.hpp` - Type definitions (1042 lines)
- `include/vj/type_compat.hpp` - Compatibility checking API (516 lines)
- `src/semantic/type.c` - Type system implementation (2009 lines)
- `src/semantic/type_compat.c` - Compatibility checking (2100+ lines)
- `src/semantic/type_checker.c` - Type inference and checking (3600+ lines)

### Testing
- `tests/type_alias/test_type_alias_coverage.c` - Type alias tests (11 tests, 280 lines)
- Various semantic tests - Type compatibility and inference

## Summary

The VJ type system provides a sophisticated, statically-typed foundation:
- ✅ Rich type hierarchy (primitives, compounds, generics, aliases, interfaces)
- ✅ Comprehensive type compatibility with coercion rules
- ✅ Type inference with Hindley-Milner unification
- ✅ Generic constraint validation
- ✅ Interface implementation checking
- ✅ High performance with caching and optimizations
- ⚠️ Type inference partial (local vars only, full HM pending)
- ⚠️ Interface tests incomplete (30% coverage, needs expansion)

The architecture supports future enhancements like higher-kinded types, type classes, and dependent types.
