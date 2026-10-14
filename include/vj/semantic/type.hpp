#pragma once
/**
 * @file semantic/type.hpp
 * @brief C++20 Type System Class Hierarchy for VJ Language
 *
 * This header defines the modern C++ type system interface while maintaining
 * full ABI compatibility with the C Type layout. The TypeInterner provides
 * structural type deduplication (interning) for efficient type comparison.
 *
 * Design:
 * - Type hierarchy with virtual base class for polymorphism
 * - Immutable types after creation (passed via TypeRef = const Type*)
 * - TypeInterner manages all type instances (singleton-like)
 * - Thread-safe type deduplication via std::unordered_map
 * - Full C interop via extern "C" functions in src/semantic/type_interop.cpp
 *
 * Usage:
 *   \code
 *   auto& interner = TypeInterner::instance();
 *   TypeRef int_type = interner.get_int();
 *   TypeRef arr_type = interner.make_array(int_type, 10);
 *   \endcode
 */

#include "vj/type.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <memory>

namespace vj::types {

template <typename T>
using optional_t = std::optional<T>;
inline constexpr auto nullopt_v = std::nullopt;

// ============================================================================
// Type Reference Alias (types owned by TypeInterner)
// ============================================================================

// Use const Type* to reference types (owned by TypeInterner)
using TypeRef = const ::Type*;

// ============================================================================
// Type Utilities (C++ convenience functions)
// ============================================================================

/**
 * @brief Get human-readable string for a TypeKind
 */
std::string type_kind_to_string(TypeKind kind);

/**
 * @brief Get human-readable string for a type
 */
std::string type_to_string_cpp(const ::Type* type);

/**
 * @brief Check if two types are structurally equivalent
 * (interned types use pointer equality)
 */
bool types_equivalent(TypeRef a, TypeRef b);

/**
 * @brief Extract type information safely with optional
 * (null-safe accessors for C structs)
 */

// Helper for array types
optional_t<TypeRef> get_array_element_type(TypeRef type);
optional_t<int64_t> get_array_fixed_size(TypeRef type);

// Helper for function types
optional_t<std::vector<TypeRef>> get_function_param_types(TypeRef type);
optional_t<TypeRef> get_function_return_type(TypeRef type);

// Helper for struct types
optional_t<std::string_view> get_struct_name(TypeRef type);
optional_t<size_t> get_struct_field_count(TypeRef type);

// ============================================================================
// Type Interner — Structural Type Deduplication (Thread-Safe)
// ============================================================================

/**
 * Manages all type instances in the system.
 *
 * Guarantees:
 * - Each unique type structure exists exactly once in memory
 * - Pointer equality (==) is sufficient for type equivalence
 * - Thread-safe via internal locking
 * - All types are immutable after construction
 *
 * Implementation:
 * - Maintains an internal hash table of type signatures -> Type*
 * - Signatures are computed from type structure (kind, size, etc.)
 * - Wraps C API TypeContext for ABI compatibility
 *
 * Example:
 * ```cpp
 * auto& interner = TypeInterner::instance();
 * TypeRef array_10_ints = interner.make_array(interner.get_int(), 10);
 * TypeRef another_arr = interner.make_array(interner.get_int(), 10);
 * assert(array_10_ints == another_arr);  // Same pointer == interned
 * ```
 */
class TypeInterner {
   public:
    // Singleton accessor
    static TypeInterner& instance();

    // Non-copyable
    TypeInterner(const TypeInterner&) = delete;
    TypeInterner& operator=(const TypeInterner&) = delete;

    // Destructor
    ~TypeInterner();

    // ===== Primitive Type Accessors (cached) =====

    TypeRef get_void();
    TypeRef get_null();
    TypeRef get_bool();
    TypeRef get_int();
    TypeRef get_float();
    TypeRef get_string();
    TypeRef get_any();
    TypeRef get_never();
    TypeRef get_unknown();
    TypeRef get_error();

    // ===== Type Construction (Interning) =====

    /**
     * Create or retrieve an array type (interned).
     * @param element_type Type of array elements
     * @param size Fixed size (-1 for dynamic)
     * @return Interned TypeRef
     */
    TypeRef make_array(TypeRef element_type, int64_t size = -1);

    /**
     * Create or retrieve a function type (interned).
     * @param params Parameter types (vector)
     * @param ret Return type
     * @param variadic Whether function accepts variadic args
     * @return Interned TypeRef
     */
    TypeRef make_function(const std::vector<TypeRef>& param_types, TypeRef return_type,
                          bool variadic = false);

    /**
     * Borrow a contiguous parameter view for the duration of construction.
     * The interner copies the references into its arena-owned representation;
     * the caller retains ownership of the input storage.
     */
    TypeRef make_function(std::span<const TypeRef> param_types, TypeRef return_type,
                          bool variadic = false);

    /**
     * Create or retrieve a pointer type (interned).
     * @param pointee Type being pointed to
     * @param mutable_ptr Whether pointer is mutable
     * @return Interned TypeRef
     */
    TypeRef make_pointer(TypeRef pointee, bool mutable_ptr = true);

    /**
     * Create or retrieve a reference type (interned).
     * @param referenced Type being referenced
     * @param mutable_ref Whether reference is mutable
     * @return Interned TypeRef
     */
    TypeRef make_reference(TypeRef referenced, bool mutable_ref = false);

    /**
     * Create a type variable for type inference.
     * @param name Optional name for error messages
     * @return New TypeRef
     */
    TypeRef make_type_var(std::string_view name = "");

    // ===== Type Modification (Immutable) =====

    /**
     * Create a copy of type with modified flags.
     * @param type Original type
     * @param nullable Whether type can be null
     * @return New TypeRef with nullable flag set
     */
    TypeRef with_nullable(TypeRef type, bool nullable = true);

    /**
     * Create a copy of type with const flag.
     * @param type Original type
     * @param is_const Whether type is const
     * @return New TypeRef with const flag set
     */
    TypeRef with_const(TypeRef type, bool is_const = true);

    // ===== Statistics =====

    /**
     * Total number of interned types.
     */
    uint32_t total_types();

    // ===== Internal Access (for C interop) =====

    /**
     * Get underlying C TypeContext (for C interop layer).
     * @return Pointer to internal TypeContext
     */
    ::TypeContext* context() const noexcept {
        return ctx_.get();
    }

   private:
    struct TypeContextDeleter {
        void operator()(::TypeContext* context) const noexcept;
    };

    // Constructor (private - use instance())
    explicit TypeInterner(::TypeContext* ctx);

    // Internal state
    std::unique_ptr<::TypeContext, TypeContextDeleter> ctx_;
    mutable std::mutex lock_;  // Protects internal maps (mutable for const methods)

    std::unordered_map<std::string, bool> interned_;  // Signature -> interned

    // Static instance holder
    static std::unique_ptr<TypeInterner> singleton_;
};

}  // namespace vj::types

// C API remains fully available from vj/type.hpp (included via vj/type.hpp)
// C interop functions are in src/semantic/type_interop.cpp
