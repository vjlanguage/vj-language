#pragma once
/**
 * @file types_view.hpp
 * @brief C++20 read-only views for the public runtime type descriptors.
 *
 * The C-compatible `VjTypeInfo` layout remains unchanged.  These wrappers
 * provide scoped enums and non-owning accessors for C++ callers without
 * taking ownership of any descriptor or metadata graph.
 */

#include "vj/types.hpp"

#include <cassert>
#include <cstdint>
#include <string_view>

namespace vj {

enum class RuntimeTypeKind : int {
    Void = VJ_TYPE_VOID,
    Null = VJ_TYPE_NULL,
    Bool = VJ_TYPE_BOOL,
    Int = VJ_TYPE_INT,
    Float = VJ_TYPE_FLOAT,
    String = VJ_TYPE_STRING,
    Array = VJ_TYPE_ARRAY,
    Map = VJ_TYPE_MAP,
    Function = VJ_TYPE_FUNCTION,
    Closure = VJ_TYPE_CLOSURE,
    Class = VJ_TYPE_CLASS,
    Instance = VJ_TYPE_INSTANCE,
    Module = VJ_TYPE_MODULE,
    Any = VJ_TYPE_ANY,
    Struct = VJ_TYPE_STRUCT,
    Enum = VJ_TYPE_ENUM,
    Interface = VJ_TYPE_INTERFACE,
    Union = VJ_TYPE_UNION,
    Opaque = VJ_TYPE_OPAQUE,
    Count = VJ_TYPE_COUNT,
    Invalid = VJ_TYPE_INVALID,
};

enum class RuntimeTypeFlag : uint32_t {
    None = VJ_TYPEFLAG_NONE,
    Primitive = VJ_TYPEFLAG_PRIMITIVE,
    Reference = VJ_TYPEFLAG_REFERENCE,
    Nullable = VJ_TYPEFLAG_NULLABLE,
    Immutable = VJ_TYPEFLAG_IMMUTABLE,
    Builtin = VJ_TYPEFLAG_BUILTIN,
};

[[nodiscard]] constexpr RuntimeTypeKind runtime_type_kind(VjTypeKind kind) noexcept {
    return static_cast<RuntimeTypeKind>(kind);
}

[[nodiscard]] constexpr uint32_t runtime_type_flag_bits(RuntimeTypeFlag flag) noexcept {
    return static_cast<uint32_t>(flag);
}

/** Non-owning read-only view over a public `VjTypeInfo` descriptor. */
class RuntimeTypeInfoView {
   public:
    explicit RuntimeTypeInfoView(const VjTypeInfo* info) noexcept : info_(info) {
        assert(info != nullptr && "RuntimeTypeInfoView: null descriptor");
    }

    [[nodiscard]] RuntimeTypeKind kind() const noexcept {
        return runtime_type_kind(info_->kind);
    }

    [[nodiscard]] VjTypeKind c_kind() const noexcept {
        return info_->kind;
    }

    [[nodiscard]] bool is(RuntimeTypeKind expected) const noexcept {
        return kind() == expected;
    }

    [[nodiscard]] bool has_flag(RuntimeTypeFlag flag) const noexcept {
        return (info_->flags & runtime_type_flag_bits(flag)) != 0;
    }

    [[nodiscard]] std::string_view name() const noexcept {
        return info_->name ? std::string_view(info_->name) : std::string_view{};
    }

    [[nodiscard]] std::string_view module_name() const noexcept {
        return info_->module_name ? std::string_view(info_->module_name)
                                  : std::string_view{};
    }

    [[nodiscard]] uint32_t id() const noexcept {
        return info_->id;
    }

    [[nodiscard]] size_t field_count() const noexcept {
        return info_->field_count;
    }

    [[nodiscard]] size_t method_count() const noexcept {
        return info_->method_count;
    }

    [[nodiscard]] size_t variant_count() const noexcept {
        return info_->variant_count;
    }

    [[nodiscard]] const VjTypeInfo* raw() const noexcept {
        return info_;
    }

   private:
    const VjTypeInfo* info_;
};

}  // namespace vj
