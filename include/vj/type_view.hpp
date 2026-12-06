#pragma once
/**
 * @file type_view.hpp
 * @brief Phase 6 — C++20 type-safe wrappers for the VJ Type system
 *
 * Provides two components:
 *
 *  1. `TypeKindEnum` — scoped `enum class` mirroring the C `TypeKind` values,
 *     with category-testing helpers (is_primitive, is_compound, etc.).
 *
 *  2. `TypeView` — non-owning read-only wrapper around a `const Type*` that
 *     exposes a type-safe C++ API: kind queries, flag checks, and accessors
 *     for the underlying data variants.
 *
 * Memory is owned entirely by the VJ Arena/type system; `TypeView` never
 * allocates or frees anything.
 *
 * Usage:
 * @code
 * using namespace vj;
 * const Type* raw = type_create_int(arena);
 * TypeView tv(raw);
 *
 * if (tv.is_primitive()) { ... }
 * if (tv.kind() == TypeKindEnum::Int) { ... }
 * if (tv.is_nullable()) { ... }
 * @endcode
 */

#include "vj/type.hpp"

using enum TypeFlags;
using enum TypeKind;
#include <cassert>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace vj {

/**
 * @brief Move-only owner for initialized TypeContext contents.
 *
 * TypeContext storage itself may be stack-allocated and its Arena remains
 * externally owned; the guard owns the initialized type-system resources.
 */
class TypeContextGuard final {
   public:
    explicit TypeContextGuard(TypeContext* context = nullptr) noexcept : context_(context) {}

    TypeContextGuard(const TypeContextGuard&) = delete;
    TypeContextGuard& operator=(const TypeContextGuard&) = delete;

    TypeContextGuard(TypeContextGuard&& other) noexcept : context_(other.context_) {
        other.context_ = nullptr;
    }

    TypeContextGuard& operator=(TypeContextGuard&& other) noexcept {
        if (this != &other) {
            reset();
            context_ = other.context_;
            other.context_ = nullptr;
        }
        return *this;
    }

    ~TypeContextGuard() noexcept { reset(); }

    [[nodiscard]] explicit operator bool() const noexcept { return context_ != nullptr; }
    [[nodiscard]] TypeContext* raw() const noexcept { return context_; }

    [[nodiscard]] TypeContext* release() noexcept {
        TypeContext* context = context_;
        context_ = nullptr;
        return context;
    }

    void reset(TypeContext* context = nullptr) noexcept {
        if (context_) {
            type_context_destroy(context_);
        }
        context_ = context;
    }

   private:
    TypeContext* context_ = nullptr;
};

// =============================================================================
// TypeKindEnum — scoped mirror of the C TypeKind enum
// =============================================================================

/**
 * @brief Scoped C++20 enum mirroring `TypeKind`.
 *
 * Underlying values are identical to the C enum so that
 * `static_cast<TypeKind>(TypeKindEnum::Int)` is always valid.
 */
enum class TypeKindEnum : int {
    // Primitives
    Void = static_cast<int>(TypeKind::TYPE_VOID),
    Null = static_cast<int>(TypeKind::TYPE_NULL),
    Bool = static_cast<int>(TypeKind::TYPE_BOOL),
    Int = static_cast<int>(TypeKind::TYPE_INT),
    Float = static_cast<int>(TypeKind::TYPE_FLOAT),
    String = static_cast<int>(TypeKind::TYPE_STRING),

    // Compound
    Array = static_cast<int>(TypeKind::TYPE_ARRAY),
    Function = static_cast<int>(TypeKind::TYPE_FUNCTION),
    Struct = static_cast<int>(TypeKind::TYPE_STRUCT),
    Interface = static_cast<int>(TypeKind::TYPE_INTERFACE),
    Union = static_cast<int>(TypeKind::TYPE_UNION),
    Pointer = static_cast<int>(TypeKind::TYPE_POINTER),
    Reference = static_cast<int>(TypeKind::TYPE_REFERENCE),

    // Special
    Any = static_cast<int>(TypeKind::TYPE_ANY),
    Object = static_cast<int>(TypeKind::TYPE_OBJECT),
    Never = static_cast<int>(TypeKind::TYPE_NEVER),
    Unknown = static_cast<int>(TypeKind::TYPE_UNKNOWN),
    Error = static_cast<int>(TypeKind::TYPE_ERROR),
    Var = static_cast<int>(TypeKind::TYPE_VAR),
    Alias = static_cast<int>(TypeKind::TYPE_ALIAS),
    Task = static_cast<int>(TypeKind::TYPE_TASK),
    Bytes = static_cast<int>(TypeKind::TYPE_BYTES),
};

/** Convert TypeKindEnum → TypeKind for C API calls. */
[[nodiscard]] constexpr TypeKind to_c(TypeKindEnum k) noexcept {
    return static_cast<TypeKind>(k);
}

/** Convert TypeKind → TypeKindEnum for typed results. */
[[nodiscard]] constexpr TypeKindEnum from_c(TypeKind k) noexcept {
    return static_cast<TypeKindEnum>(k);
}

// =============================================================================
// TypeFlagEnum — scoped mirror of the C TypeFlags enum
// =============================================================================

enum class TypeFlagEnum : uint32_t {
    None = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NONE),
    Nullable = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE),
    Const = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_CONST),
    Reference = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_REFERENCE),
    Optional = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_OPTIONAL),
    Inferred = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_INFERRED),
    Generic = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_GENERIC),
    Builtin = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_BUILTIN),
};

// =============================================================================
// TypeView — non-owning read-only view over a const Type*
// =============================================================================

/**
 * @brief Read-only C++20 view over a VJ `Type`.
 *
 * Provides category predicates, flag queries, and typed accessors.
 * The pointer must remain valid for the view's lifetime.
 */
class TypeView {
   public:
    /** Construct from a non-null Type pointer. */
    explicit TypeView(const Type* type) noexcept : type_(type) {
        assert(type != nullptr && "TypeView: null type pointer");
    }

    // Default copy/move — it's just a pointer wrapper
    TypeView(const TypeView&) = default;
    TypeView& operator=(const TypeView&) = default;

    // -----------------------------------------------------------------------
    // Kind
    // -----------------------------------------------------------------------

    /** @return The scoped kind enum. */
    [[nodiscard]] TypeKindEnum kind() const noexcept {
        return from_c(type_->kind);
    }

    /** @return The canonical name for named struct/interface/alias types. */
    [[nodiscard]] std::string_view name() const noexcept {
        if (type_->kind == TYPE_STRUCT) {
            const auto& structure = type_->as.structure;
            return structure.name ? std::string_view{structure.name, structure.name_length}
                                  : std::string_view{};
        }
        if (type_->kind == TYPE_INTERFACE) {
            const auto& interface_type = type_->as.interface_type;
            return interface_type.name ? std::string_view{interface_type.name,
                                                          interface_type.name_length}
                                       : std::string_view{};
        }
        if (type_->kind == TYPE_ALIAS) {
            const auto& alias = type_->as.alias;
            return alias.name ? std::string_view{alias.name, alias.name_length}
                              : std::string_view{};
        }
        return {};
    }

    /** @return The raw C TypeKind (for passing to C APIs). */
    [[nodiscard]] TypeKind c_kind() const noexcept {
        return type_->kind;
    }

    // -----------------------------------------------------------------------
    // Category predicates
    // -----------------------------------------------------------------------

    /** True for void, null, bool, int, float, string. */
    [[nodiscard]] bool is_primitive() const noexcept {
        switch (type_->kind) {
            case TYPE_VOID:
            case TYPE_NULL:
            case TYPE_BOOL:
            case TYPE_INT:
            case TYPE_FLOAT:
            case TYPE_STRING:
                return true;
            default:
                return false;
        }
    }

    /** True for array, function, struct, interface, union. */
    [[nodiscard]] bool is_compound() const noexcept {
        switch (type_->kind) {
            case TYPE_ARRAY:
            case TYPE_FUNCTION:
            case TYPE_STRUCT:
            case TYPE_INTERFACE:
            case TYPE_UNION:
                return true;
            default:
                return false;
        }
    }

    /** True for pointer or reference. */
    [[nodiscard]] bool is_indirect() const noexcept {
        return type_->kind == TYPE_POINTER || type_->kind == TYPE_REFERENCE;
    }

    /** True for any, never, unknown, error, var, alias. */
    [[nodiscard]] bool is_special() const noexcept {
        switch (type_->kind) {
            case TYPE_ANY:
            case TYPE_NEVER:
            case TYPE_UNKNOWN:
            case TYPE_ERROR:
            case TYPE_VAR:
            case TYPE_ALIAS:
                return true;
            default:
                return false;
        }
    }

    /** True for int, float (numeric primitives). */
    [[nodiscard]] bool is_numeric() const noexcept {
        return type_->kind == TYPE_INT || type_->kind == TYPE_FLOAT;
    }

    /** True if the type has generic parameters. */
    [[nodiscard]] bool is_generic() const noexcept {
        return (type_->flags & TYPE_FLAG_GENERIC) != 0;
    }

    // -----------------------------------------------------------------------
    // Flag queries
    // -----------------------------------------------------------------------

    /** True if the type can hold null (T?). */
    [[nodiscard]] bool is_nullable() const noexcept {
        return (type_->flags & TYPE_FLAG_NULLABLE) != 0;
    }

    /** True if the type was inferred rather than annotated. */
    [[nodiscard]] bool is_inferred() const noexcept {
        return (type_->flags & TYPE_FLAG_INFERRED) != 0;
    }

    /** True if the type is a builtin. */
    [[nodiscard]] bool is_builtin() const noexcept {
        return (type_->flags & TYPE_FLAG_BUILTIN) != 0;
    }

    /** True if the type is const/immutable. */
    [[nodiscard]] bool is_const() const noexcept {
        return (type_->flags & TYPE_FLAG_CONST) != 0;
    }

    /** Raw flags word. */
    [[nodiscard]] uint32_t flags() const noexcept {
        return type_->flags;
    }

    /** Unique type id. */
    [[nodiscard]] uint32_t id() const noexcept {
        return type_->id;
    }

    /** Identifier for an unresolved type variable; zero for other kinds. */
    [[nodiscard]] uint32_t var_id() const noexcept {
        return type_->kind == TYPE_VAR ? type_->as.var.id : 0;
    }

    /** Borrow the arena-owned name of an unresolved type variable. */
    [[nodiscard]] const char* var_name() const noexcept {
        return type_->kind == TYPE_VAR ? type_->as.var.name : nullptr;
    }

    // -----------------------------------------------------------------------
    // Typed data accessors (return optional so callers don't mis-use them)
    // -----------------------------------------------------------------------

    /**
     * @brief Access array-type data.
     * @return Pointer to TypeArray if kind == Array, else nullptr.
     */
    [[nodiscard]] const TypeTask* as_task() const noexcept {
        return (type_->kind == TYPE_TASK) ? &type_->as.task : nullptr;
    }

    [[nodiscard]] const TypeArray* as_array() const noexcept {
        return (type_->kind == TYPE_ARRAY) ? &type_->as.array : nullptr;
    }

    /**
     * @brief Access function-type data.
     * @return Pointer to TypeFunction if kind == Function, else nullptr.
     */
    [[nodiscard]] const TypeFunction* as_function() const noexcept {
        return (type_->kind == TYPE_FUNCTION) ? &type_->as.function : nullptr;
    }

    /** Borrow the arena-owned parameter list of a function type. */
    [[nodiscard]] std::span<const Type* const> function_parameters() const noexcept {
        if (type_->kind != TYPE_FUNCTION || type_->as.function.param_types == nullptr) {
            return {};
        }
        return {type_->as.function.param_types, type_->as.function.param_count};
    }

    [[nodiscard]] std::span<const TypeParam> function_type_parameters() const noexcept {
        if (type_->kind != TYPE_FUNCTION || !type_->as.function.type_params) return {};
        return {type_->as.function.type_params, type_->as.function.type_param_count};
    }

    /**
     * @brief Access struct-type data.
     * @return Pointer to TypeStruct if kind == Struct, else nullptr.
     */
    [[nodiscard]] const TypeStruct* as_struct() const noexcept {
        return (type_->kind == TYPE_STRUCT) ? &type_->as.structure : nullptr;
    }

    /** @brief Access mutable struct metadata at an explicit compiler-owned mutation boundary. */
    [[nodiscard]] TypeStruct* mutable_struct() const noexcept {
        return (type_->kind == TYPE_STRUCT) ? const_cast<TypeStruct*>(&type_->as.structure)
                                             : nullptr;
    }

    /** @brief Access alias-type data. */
    [[nodiscard]] const TypeAlias* as_alias() const noexcept {
        return (type_->kind == TYPE_ALIAS) ? &type_->as.alias : nullptr;
    }

    /** @brief Borrow the target type of an alias, if one has been resolved. */
    [[nodiscard]] Type* alias_target() const noexcept {
        return (type_->kind == TYPE_ALIAS) ? type_->as.alias.aliased_type : nullptr;
    }

    /** Borrow the arena-owned field descriptors of a struct type. */
    [[nodiscard]] std::span<const TypeField> struct_fields() const noexcept {
        if (type_->kind != TYPE_STRUCT || type_->as.structure.fields == nullptr) {
            return {};
        }
        return {type_->as.structure.fields, type_->as.structure.field_count};
    }

    [[nodiscard]] std::span<const TypeParam> struct_type_parameters() const noexcept {
        if (type_->kind != TYPE_STRUCT || !type_->as.structure.type_params) return {};
        return {type_->as.structure.type_params, type_->as.structure.type_param_count};
    }

    [[nodiscard]] std::span<const Type* const> struct_applied_arguments() const noexcept {
        if (type_->kind != TYPE_STRUCT || !type_->as.structure.applied_args) return {};
        return {type_->as.structure.applied_args, type_->as.structure.applied_arg_count};
    }

    [[nodiscard]] std::span<const Type* const> struct_implemented_interfaces() const noexcept {
        if (type_->kind != TYPE_STRUCT || !type_->as.structure.implemented_interfaces) return {};
        return {type_->as.structure.implemented_interfaces,
                type_->as.structure.implemented_interface_count};
    }

    [[nodiscard]] std::span<const TypeStructMethod> struct_methods() const noexcept {
        if (type_->kind != TYPE_STRUCT || !type_->as.structure.methods) return {};
        return {type_->as.structure.methods, type_->as.structure.method_count};
    }

    /**
     * @brief Access interface-type data.
     * @return Pointer to TypeInterface if kind == Interface, else nullptr.
     */
    [[nodiscard]] const TypeInterface* as_interface() const noexcept {
        return (type_->kind == TYPE_INTERFACE) ? &type_->as.interface_type : nullptr;
    }

    /** @brief Access mutable interface metadata at an explicit compiler-owned mutation boundary. */
    [[nodiscard]] TypeInterface* mutable_interface() const noexcept {
        return (type_->kind == TYPE_INTERFACE)
                   ? const_cast<TypeInterface*>(&type_->as.interface_type)
                   : nullptr;
    }

    [[nodiscard]] std::span<const TypeInterfaceMethod> interface_methods() const noexcept {
        if (type_->kind != TYPE_INTERFACE || !type_->as.interface_type.methods) return {};
        return {type_->as.interface_type.methods, type_->as.interface_type.method_count};
    }

    [[nodiscard]] std::span<const TypeInterfaceField> interface_fields() const noexcept {
        if (type_->kind != TYPE_INTERFACE || !type_->as.interface_type.fields) return {};
        return {type_->as.interface_type.fields, type_->as.interface_type.field_count};
    }

    [[nodiscard]] std::span<const Type* const> interface_bases() const noexcept {
        if (type_->kind != TYPE_INTERFACE || !type_->as.interface_type.base_interfaces) return {};
        return {type_->as.interface_type.base_interfaces, type_->as.interface_type.base_count};
    }

    [[nodiscard]] std::span<const TypeParam> interface_type_parameters() const noexcept {
        if (type_->kind != TYPE_INTERFACE || !type_->as.interface_type.type_params) return {};
        return {type_->as.interface_type.type_params, type_->as.interface_type.type_param_count};
    }

    [[nodiscard]] std::span<const Type* const> interface_applied_arguments() const noexcept {
        if (type_->kind != TYPE_INTERFACE || !type_->as.interface_type.applied_args) return {};
        return {type_->as.interface_type.applied_args, type_->as.interface_type.applied_arg_count};
    }

    /** Borrow the AST declaration associated with an interface type, if any. */
    [[nodiscard]] const ASTInterfaceDecl* interface_declaration() const noexcept {
        return type_->kind == TYPE_INTERFACE ? type_->as.interface_type.decl : nullptr;
    }

    /**
     * @brief Access union-type data.
     * @return Pointer to TypeUnion if kind == Union, else nullptr.
     */
    [[nodiscard]] const TypeUnion* as_union() const noexcept {
        return (type_->kind == TYPE_UNION) ? &type_->as.union_type : nullptr;
    }

    /** Borrow the arena-owned variant list of a union type. */
    [[nodiscard]] std::span<const Type* const> union_variants() const noexcept {
        if (type_->kind != TYPE_UNION || type_->as.union_type.variants == nullptr) {
            return {};
        }
        return {type_->as.union_type.variants, type_->as.union_type.variant_count};
    }

    /**
     * @brief Access pointer-type data.
     * @return Pointer to TypePointer if kind == Pointer, else nullptr.
     */
    [[nodiscard]] const TypePointer* as_pointer() const noexcept {
        return (type_->kind == TYPE_POINTER) ? &type_->as.pointer : nullptr;
    }

    /** @brief Access reference-type data. */
    [[nodiscard]] const TypeReference* as_reference() const noexcept {
        return (type_->kind == TYPE_REFERENCE) ? &type_->as.reference : nullptr;
    }

    // -----------------------------------------------------------------------
    // Escape hatch
    // -----------------------------------------------------------------------

    /** @return Underlying C Type pointer. */
    [[nodiscard]] const Type* get() const noexcept {
        return type_;
    }

   private:
    const Type* type_;
};

// =============================================================================
// TypeSubstitutionView — non-owning view over an arena-owned substitution map
// =============================================================================

/**
 * @brief Read-only C++20 view over a generic type substitution.
 *
 * The substitution and all pointed-to arrays remain owned by the TypeContext
 * arena. This view deliberately has no destroy operation and is only valid
 * while that arena and substitution remain alive.
 */
class TypeSubstitutionView final {
   public:
    explicit TypeSubstitutionView(const TypeSubstitution* substitution) noexcept
        : substitution_(substitution) {}

    [[nodiscard]] explicit operator bool() const noexcept { return substitution_ != nullptr; }

    [[nodiscard]] std::size_t size() const noexcept {
        return substitution_ ? substitution_->count : 0;
    }

    [[nodiscard]] std::string_view parameter_name(std::size_t index) const noexcept {
        if (!substitution_ || index >= substitution_->count ||
            !substitution_->param_names || !substitution_->param_name_lengths ||
            !substitution_->param_names[index]) {
            return {};
        }
        return {substitution_->param_names[index], substitution_->param_name_lengths[index]};
    }

    [[nodiscard]] const Type* parameter_type(std::size_t index) const noexcept {
        if (!substitution_ || index >= substitution_->count || !substitution_->param_types) {
            return nullptr;
        }
        return substitution_->param_types[index];
    }

    [[nodiscard]] const Type* find(std::string_view name) const noexcept {
        if (substitution_ && substitution_->parameter_variables) return nullptr;
        for (std::size_t i = 0; i < size(); ++i) {
            if (parameter_name(i) == name) return parameter_type(i);
        }
        return nullptr;
    }

    [[nodiscard]] const Type* parameter_variable(std::size_t index) const noexcept {
        return substitution_ && substitution_->parameter_variables && index < size()
            ? substitution_->parameter_variables[index] : nullptr;
    }

    [[nodiscard]] const Type* find(const Type* variable) const noexcept {
        if (!variable || variable->kind != TypeKind::TYPE_VAR || !variable->as.var.origin)
            return nullptr;
        for (std::size_t index = 0; index < size(); ++index)
            if (parameter_variable(index) == variable->as.var.origin) return parameter_type(index);
        return nullptr;
    }

    [[nodiscard]] const TypeSubstitution* raw() const noexcept { return substitution_; }

   private:
    const TypeSubstitution* substitution_;
};

static_assert(std::is_trivially_copy_constructible_v<TypeSubstitutionView>);

}  // namespace vj
