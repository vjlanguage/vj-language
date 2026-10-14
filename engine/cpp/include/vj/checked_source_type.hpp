#ifndef VJ_CPP_CHECKED_SOURCE_TYPE_HPP
#define VJ_CPP_CHECKED_SOURCE_TYPE_HPP
#include "vj/type.hpp"
#include <cstdint>
#include <optional>
namespace vj::engine::cpp {
struct CheckedSourceType {
        const Type* type;
        bool nullable;
    };
    // Follow transparent aliases/inference bindings without expanding recursive
    // aggregate edges. Floyd's check rejects malformed alias-only cycles.
inline std::optional<CheckedSourceType> resolve_checked_source_type(const Type* type) {
        const auto valid_pointer = [](const Type* current) {
            const auto address = reinterpret_cast<std::uintptr_t>(current);
            return current && address >= alignof(Type) && address % alignof(Type) == 0;
        };
        const auto next = [](const Type* current) -> const Type* {
            if (!current) return nullptr;
            const auto address = reinterpret_cast<std::uintptr_t>(current);
            if (address < alignof(Type) || address % alignof(Type) != 0) return nullptr;
            if (current->kind == TypeKind::TYPE_ALIAS)
                return current->as.alias.is_resolved ? current->as.alias.aliased_type : nullptr;
            if (current->kind == TypeKind::TYPE_VAR) return current->as.var.resolved;
            return nullptr;
        };
        const Type* slow = type;
        const Type* fast = type;
        bool nullable = false;
        while (type) {
            if (!valid_pointer(type)) return std::nullopt;
            nullable |= (type->flags & static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE)) != 0;
            if (type->kind != TypeKind::TYPE_ALIAS && type->kind != TypeKind::TYPE_VAR)
                return CheckedSourceType{type, nullable};
            type = next(type);
            slow = next(slow); fast = next(next(fast));
            if (slow && fast && slow == fast) return std::nullopt;
        }
        return std::nullopt;
    }
}
#endif
