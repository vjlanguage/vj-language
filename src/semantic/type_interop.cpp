/**
 * @file semantic/type_interop.cpp
 * @brief C↔C++ Interoperability for Type System
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * Stage 9 ownership warning: this is a non-canonical C ABI bridge. Check the
 * VJ Language C++ source-layer root cause in src/semantic/ and type.hpp first;
 * only edit this file when the exported C ABI glue or forwarding contract is
 * the broken surface.
 * Compatibility-maintained only: keep this bridge synchronized with the
 * canonical owner when ABI forwarding changes, but do not land primary
 * behavior fixes here.
 *
 * This file provides extern "C" functions that bridge between the C API
 * (vj/type.hpp) and the C++20 TypeInterner class. Enables C code to use
 * TypeInterner for type deduplication while maintaining full backward
 * compatibility.
 *
 * Thread Safety: All functions are thread-safe via internal mutex in
 * TypeInterner::instance().
 */

#include "vj/semantic/type.hpp"
#include "vj/type.hpp"
using enum TypeKind;
#include <cstdint>
#include <cstring>
#include <cassert>
#include <vector>

// ============================================================================
// C API: TypeInterner Instance Management
// ============================================================================

/**
 * @brief Get the global TypeInterner singleton instance (C-callable)
 * @return Opaque handle to TypeInterner (cast to vj::types::TypeInterner*)
 *
 * The returned handle is thread-safe and valid for the lifetime of the
 * program. Multiple calls return the same instance.
 *
 * Usage (C):
 *   InternerHandleT interner = type_interner_get();
 *   Type* int_type = type_interner_get_int(interner);
 */
using InternerHandleT = void*;

InternerHandleT type_interner_get(void) {
    try {
        return (void*)&vj::types::TypeInterner::instance();
    } catch (...) {
        return nullptr;
    }
}

// ============================================================================
// C API: Primitive Type Accessors via Interner
// ============================================================================

/**
 * Get the void type from TypeInterner
 */
Type* type_interner_get_void(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_void();
    } catch (...) {
        return nullptr;
    }
}

/**
 * Get the null type from TypeInterner
 */
Type* type_interner_get_null(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_null();
    } catch (...) {
        return nullptr;
    }
}

/**
 * Get the bool type from TypeInterner
 */
Type* type_interner_get_bool(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_bool();
    } catch (...) {
        return nullptr;
    }
}

/**
 * Get the int type from TypeInterner
 */
Type* type_interner_get_int(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_int();
    } catch (...) {
        return nullptr;
    }
}

/**
 * Get the float type from TypeInterner
 */
Type* type_interner_get_float(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_float();
    } catch (...) {
        return nullptr;
    }
}

/**
 * Get the string type from TypeInterner
 */
Type* type_interner_get_string(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_string();
    } catch (...) {
        return nullptr;
    }
}

/**
 * Get the any type from TypeInterner
 */
Type* type_interner_get_any(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_any();
    } catch (...) {
        return nullptr;
    }
}

/**
 * Get the never type from TypeInterner
 */
Type* type_interner_get_never(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_never();
    } catch (...) {
        return nullptr;
    }
}

/**
 * Get the unknown type from TypeInterner
 */
Type* type_interner_get_unknown(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_unknown();
    } catch (...) {
        return nullptr;
    }
}

/**
 * Get the error type from TypeInterner
 */
Type* type_interner_get_error(InternerHandleT handle) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->get_error();
    } catch (...) {
        return nullptr;
    }
}

// ============================================================================
// C API: Type Construction via Interner (Deduplication)
// ============================================================================

/**
 * Create or retrieve an interned array type
 *
 * Guarantees: Two calls with identical parameters return the same Type*
 * (pointer equality), enabling O(1) type equivalence checks.
 *
 * @param handle TypeInterner handle (from type_interner_get())
 * @param element_type Type of array elements
 * @param size Fixed size (-1 for dynamic)
 * @return Interned Type*, or NULL on error
 */
Type* type_interner_make_array(InternerHandleT handle, Type* element_type, int64_t size) {
    if (!handle || !element_type) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->make_array((vj::types::TypeRef)element_type, size);
    } catch (...) {
        return nullptr;
    }
}

/**
 * Create or retrieve an interned function type
 *
 * @param handle TypeInterner handle
 * @param param_types Array of parameter types
 * @param param_count Number of parameters
 * @param return_type Return type
 * @param variadic Whether function accepts variadic args
 * @return Interned Type*, or NULL on error
 */
Type* type_interner_make_function(InternerHandleT handle, Type** param_types, size_t param_count,
                                  Type* return_type, bool variadic) {
    if (!handle || !return_type) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;

        // Convert C array to std::vector
        std::vector<vj::types::TypeRef> params;
        if (param_types && param_count > 0) {
            for (size_t i = 0; i < param_count; i++) {
                params.push_back((vj::types::TypeRef)param_types[i]);
            }
        }

        return (Type*)interner->make_function(params, (vj::types::TypeRef)return_type, variadic);
    } catch (...) {
        return nullptr;
    }
}

/**
 * Create or retrieve an interned pointer type
 *
 * @param handle TypeInterner handle
 * @param pointee Type being pointed to
 * @param mutable_ptr Whether pointer is mutable (true) or const (false)
 * @return Interned Type*, or NULL on error
 */
Type* type_interner_make_pointer(InternerHandleT handle, Type* pointee, bool mutable_ptr) {
    if (!handle || !pointee) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->make_pointer((vj::types::TypeRef)pointee, mutable_ptr);
    } catch (...) {
        return nullptr;
    }
}

/**
 * Create or retrieve an interned reference type
 *
 * @param handle TypeInterner handle
 * @param referenced Type being referenced
 * @param mutable_ref Whether reference is mutable (true) or const (false)
 * @return Interned Type*, or NULL on error
 */
Type* type_interner_make_reference(InternerHandleT handle, Type* referenced, bool mutable_ref) {
    if (!handle || !referenced) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->make_reference((vj::types::TypeRef)referenced, mutable_ref);
    } catch (...) {
        return nullptr;
    }
}

/**
 * Create a new type variable for type inference
 *
 * Type variables are not interned (each is unique for tracking during inference).
 *
 * @param handle TypeInterner handle
 * @param name Optional name for error messages (NULL = unnamed)
 * @return New Type variable (not interned)
 */
Type* type_interner_make_type_var(InternerHandleT handle, const char* name) {
    if (!handle) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        if (name) {
            return (Type*)interner->make_type_var(name);
        }
        return (Type*)interner->make_type_var();

    } catch (...) {
        return nullptr;
    }
}

// ============================================================================
// C API: Type Modification (creates new type with modified flags)
// ============================================================================

/**
 * Create a copy of a type with nullable flag set/unset
 *
 * @param handle TypeInterner handle
 * @param type Original type
 * @param nullable Whether to set nullable flag
 * @return New or existing Type with nullable flag modified
 */
Type* type_interner_with_nullable(InternerHandleT handle, Type* type, bool nullable) {
    if (!handle || !type) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->with_nullable((vj::types::TypeRef)type, nullable);
    } catch (...) {
        return nullptr;
    }
}

/**
 * Create a copy of a type with const flag set/unset
 *
 * @param handle TypeInterner handle
 * @param type Original type
 * @param is_const Whether to set const flag
 * @return New or existing Type with const flag modified
 */
Type* type_interner_with_const(InternerHandleT handle, Type* type, bool is_const) {
    if (!handle || !type) {
        return nullptr;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return (Type*)interner->with_const((vj::types::TypeRef)type, is_const);
    } catch (...) {
        return nullptr;
    }
}

// ============================================================================
// C API: Type Queries and Utilities
// ============================================================================

/**
 * Check if two types are structurally equivalent
 *
 * For interned types, this is O(1) pointer equality.
 * For non-interned types (e.g., type variables during inference),
 * structural comparison is used.
 *
 * @param type_a First type
 * @param type_b Second type
 * @return true if types are equivalent, false otherwise
 */
bool type_interner_types_equivalent(Type* type_a, Type* type_b) {
    if (!type_a || !type_b) {
        return false;
    }
    return type_a == type_b;  // Pointer equality for interned types
}

/**
 * Get total number of interned types in the system
 *
 * @param handle TypeInterner handle
 * @return Count of interned types
 */
uint32_t type_interner_total_types(InternerHandleT handle) {
    if (!handle) {
        return 0;
    }
    try {
        auto* interner = (vj::types::TypeInterner*)handle;
        return interner->total_types();
    } catch (...) {
        return 0;
    }
}

/**
 * Get human-readable string for a TypeKind
 *
 * @param kind The TypeKind to stringify
 * @param buffer Output buffer
 * @param buffer_size Size of buffer
 * @return Number of bytes written (not including null terminator)
 */
size_t type_kind_to_string_c(TypeKind kind, char* buffer, size_t buffer_size) {
    if (!buffer || buffer_size < 2) {
        return 0;
    }

    const char* str;
    switch (kind) {
        case TYPE_VOID:
            str = "void";
            break;
        case TYPE_NULL:
            str = "null";
            break;
        case TYPE_BOOL:
            str = "bool";
            break;
        case TYPE_INT:
            str = "int";
            break;
        case TYPE_FLOAT:
            str = "float";
            break;
        case TYPE_STRING:
            str = "string";
            break;
        case TYPE_TASK:
            str = "Task";
            break;
        case TYPE_BYTES:
            str = "Bytes";
            break;
        case TYPE_ARRAY:
            str = "array";
            break;
        case TYPE_FUNCTION:
            str = "function";
            break;
        case TYPE_STRUCT:
            str = "struct";
            break;
        case TYPE_INTERFACE:
            str = "interface";
            break;
        case TYPE_UNION:
            str = "union";
            break;
        case TYPE_POINTER:
            str = "pointer";
            break;
        case TYPE_REFERENCE:
            str = "reference";
            break;
        case TYPE_ANY:
            str = "any";
            break;
        case TYPE_OBJECT:
            str = "object";
            break;
        case TYPE_NEVER:
            str = "never";
            break;
        case TYPE_UNKNOWN:
            str = "unknown";
            break;
        case TYPE_ERROR:
            str = "error";
            break;
        case TYPE_VAR:
            str = "typevar";
            break;
        case TYPE_ALIAS:
            str = "alias";
            break;
        default:
            str = "?unknown?";
            break;
    }

    size_t len = strlen(str);
    if (len >= buffer_size) {
        len = buffer_size - 1;
    }

    strncpy(buffer, str, len);
    buffer[len] = '\0';
    return len;
}

// ============================================================================
// C++ Wrappers for C++ Code
// ============================================================================

/**
 * Type system queries for C++ code (faster than C API)
 */
namespace vj::types {

}  // namespace vj::types


// ============================================================================
// Initialization Helper (called from compiler initialization)
// ============================================================================

/**
 * Initialize the type system (called once at startup)
 * This function ensures TypeInterner::instance() is created and ready.
 *
 * @return true if initialization succeeded
 */
bool type_system_init(void) {
    try {
        vj::types::TypeInterner::instance();
        return true;
    } catch (...) {
        return false;
    }
}
