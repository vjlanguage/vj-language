/**
 * @file semantic/type_interner.cpp
 * @brief TypeInterner Implementation — Thread-Safe Type Deduplication
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * Implements the TypeInterner class for structural type deduplication.
 * Guarantees that each unique type structure exists exactly once in memory,
 * enabling O(1) type equivalence checks via pointer equality.
 */

#include "vj/arena.hpp"
#include "vj/semantic/type.hpp"
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>
#include <string_view>
#include "../utils/vj_alloc.hpp"
#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;
using enum TypeFlags;

namespace vj::types {

// ============================================================================
// Singleton Instance
// ============================================================================

std::unique_ptr<TypeInterner> TypeInterner::singleton_;

// ============================================================================
// Constructor/Destructor
// ============================================================================

TypeInterner::TypeInterner(::TypeContext* ctx) : ctx_(ctx) {
    // Constructor takes ownership of existing TypeContext
    assert(ctx_ != nullptr);
}

void TypeInterner::TypeContextDeleter::operator()(::TypeContext* context) const noexcept {
    if (context) {
        type_context_destroy(context);
        vj_heap_free(context);
    }
}

TypeInterner::~TypeInterner() = default;

// ============================================================================
// Singleton Access
// ============================================================================

TypeInterner& TypeInterner::instance() {
    if (!singleton_) {
        // Create a default context with 1MB arena
        ::TypeContext* ctx = (::TypeContext*)vj_heap_alloc(sizeof(::TypeContext));
        if (!ctx) {
            std::abort();
        }
        ctx->arena = arena_create(static_cast<size_t>(1024ULL * 1024ULL));  // 1MB default
        if (!ctx->arena) {
            vj_heap_free(ctx);
            std::abort();
        }
        ctx->type_count = 0;
        singleton_.reset(new TypeInterner(ctx));
    }
    return *singleton_;
}

// ============================================================================
// Signature Generation for Interning
// ============================================================================

/**
 * Generate a unique signature for a type based on its structure.
 * Used as key in the intern table (unordered_map).
 *
 * Signatures must be consistent and deterministic:
 * - Same type structure → same signature
 * - Different types → different signatures (no collisions)
 */

// ============================================================================
// Primitive Type Accessors
// ============================================================================

TypeRef TypeInterner::get_void() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_void(ctx_.get());
}

TypeRef TypeInterner::get_null() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_null(ctx_.get());
}

TypeRef TypeInterner::get_bool() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_bool(ctx_.get());
}

TypeRef TypeInterner::get_int() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_int(ctx_.get());
}

TypeRef TypeInterner::get_float() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_float(ctx_.get());
}

TypeRef TypeInterner::get_string() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_string(ctx_.get());
}

TypeRef TypeInterner::get_any() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_any(ctx_.get());
}

TypeRef TypeInterner::get_never() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_never(ctx_.get());
}

TypeRef TypeInterner::get_unknown() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_unknown(ctx_.get());
}

TypeRef TypeInterner::get_error() {
    std::lock_guard<std::mutex> const guard(lock_);
    return type_error(ctx_.get());
}

// ============================================================================
// Type Construction
// ============================================================================

TypeRef TypeInterner::make_array(TypeRef element_type, int64_t size) {
    std::lock_guard<std::mutex> const guard(lock_);
    ::Type const* arr_type = type_array(ctx_.get(), (::Type*)element_type, size);
    return arr_type;
}

TypeRef TypeInterner::make_function(const std::vector<TypeRef>& param_types, TypeRef return_type,
                                    bool variadic) {
    return make_function(std::span<const TypeRef>(param_types), return_type, variadic);
}

TypeRef TypeInterner::make_function(std::span<const TypeRef> param_types, TypeRef return_type,
                                    bool variadic) {
    std::lock_guard<std::mutex> const guard(lock_);

    // Build a temporary borrowed buffer. `type_function` copies the entries
    // into the arena-owned Type representation; this vector must not become
    // part of the TypeContext ownership graph.
    std::vector<::Type*> param_array;
    param_array.reserve(param_types.size());
    for (TypeRef const param_type : param_types) {
        param_array.push_back(const_cast<::Type*>(param_type));
    }

    ::Type const* func_type = type_function(ctx_.get(), param_array.data(),
                                            static_cast<uint32_t>(param_array.size()),
                                            (::Type*)return_type, variadic);
    return func_type;
}

TypeRef TypeInterner::make_pointer(TypeRef pointee, bool mutable_ptr) {
    std::lock_guard<std::mutex> const guard(lock_);
    ::Type const* ptr_type = type_pointer(ctx_.get(), (::Type*)pointee, mutable_ptr);
    return ptr_type;
}

TypeRef TypeInterner::make_reference(TypeRef referenced, bool mutable_ref) {
    std::lock_guard<std::mutex> const guard(lock_);
    ::Type const* ref_type = type_reference(ctx_.get(), (::Type*)referenced, mutable_ref);
    return ref_type;
}

TypeRef TypeInterner::make_type_var(std::string_view name) {
    std::lock_guard<std::mutex> const guard(lock_);
    ::Type const* var_type = type_var_new(ctx_.get(), name.empty() ? nullptr : name.data());
    return var_type;
}

// ============================================================================
// Type Modification
// ============================================================================

TypeRef TypeInterner::with_nullable(TypeRef type, bool nullable) {
    std::lock_guard<std::mutex> const guard(lock_);
    // Mark type as nullable/non-nullable
    if (nullable) {
        ((::Type*)type)->flags |= TYPE_FLAG_NULLABLE;
    } else {
        ((::Type*)type)->flags &= ~TYPE_FLAG_NULLABLE;
    }
    return type;
}

TypeRef TypeInterner::with_const(TypeRef type, bool is_const) {
    std::lock_guard<std::mutex> const guard(lock_);
    // Mark type as const
    if (is_const) {
        ((::Type*)type)->flags |= TYPE_FLAG_CONST;
    } else {
        ((::Type*)type)->flags &= ~TYPE_FLAG_CONST;
    }
    return type;
}

// ============================================================================
// Statistics
// ============================================================================

uint32_t TypeInterner::total_types() {
    std::lock_guard<std::mutex> const guard(lock_);
    return ctx_->type_count;
}

// ============================================================================
// Utility Functions
// ============================================================================

std::string type_kind_to_string(TypeKind kind) {
    switch (kind) {
        case TYPE_VOID:
            return "void";
        case TYPE_NULL:
            return "null";
        case TYPE_BOOL:
            return "bool";
        case TYPE_INT:
            return "int";
        case TYPE_FLOAT:
            return "float";
        case TYPE_STRING:
            return "string";
        case TYPE_ARRAY:
            return "array";
        case TYPE_FUNCTION:
            return "function";
        case TYPE_STRUCT:
            return "struct";
        case TYPE_INTERFACE:
            return "interface";
        case TYPE_UNION:
            return "union";
        case TYPE_POINTER:
            return "pointer";
        case TYPE_REFERENCE:
            return "reference";
        case TYPE_ANY:
            return "any";
        case TYPE_OBJECT:
            return "object";
        case TYPE_NEVER:
            return "never";
        case TYPE_UNKNOWN:
            return "unknown";
        case TYPE_ERROR:
            return "error";
        case TYPE_VAR:
            return "typevar";
        case TYPE_ALIAS:
            return "alias";
        default:
            return "?unknown?";
    }
}

std::string type_to_string_cpp(const ::Type* type) {
    // Delegate to existing C API if available
    char buffer[256];
    if (type_to_string(type, buffer, sizeof(buffer))) {
        return std::string(buffer);
    }

    // Fallback
    return "Type(" + std::to_string(type->id) + ")";
}

bool types_equivalent(TypeRef a, TypeRef b) {
    // Interned types use pointer equality for fast comparison
    return a == b;
}

// ============================================================================
// Optional Accessors for Type Information
// ============================================================================

optional_t<TypeRef> get_array_element_type(TypeRef type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Array) {
        return nullopt_v;
    }
    return vj::TypeView(type).as_array()->element_type;
}

optional_t<int64_t> get_array_fixed_size(TypeRef type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Array) {
        return nullopt_v;
    }
    return vj::TypeView(type).as_array()->size;
}

optional_t<std::vector<TypeRef>> get_function_param_types(TypeRef type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Function) {
        return nullopt_v;
    }

    std::vector<TypeRef> params;
    auto const function_view = vj::TypeView(type);
    for (const Type* param : function_view.function_parameters()) {
        params.push_back(param);
    }
    return params;
}

optional_t<TypeRef> get_function_return_type(TypeRef type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Function) {
        return nullopt_v;
    }
    return vj::TypeView(type).as_function()->return_type;
}

optional_t<std::string_view> get_struct_name(TypeRef type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Struct) {
        return nullopt_v;
    }
    return vj::TypeView(type).name();
}

optional_t<size_t> get_struct_field_count(TypeRef type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Struct) {
        return nullopt_v;
    }
    return vj::TypeView(type).struct_fields().size();
}

}  // namespace vj::types
