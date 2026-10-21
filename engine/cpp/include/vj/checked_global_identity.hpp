#pragma once

#include "vj/checked_linked_program.hpp"

namespace vj::engine::cpp {

// A data declaration is a distinct namespace, never a function or table offset.
struct CheckedGlobalId final {
    CheckedPackageId package;
    std::uint64_t symbol = 0;
    friend bool operator==(const CheckedGlobalId&, const CheckedGlobalId&) = default;
};
struct CheckedGlobalIdHash final {
    std::size_t operator()(const CheckedGlobalId& id) const noexcept {
        return CheckedFunctionIdHash{}({id.package, id.symbol});
    }
};
enum class CheckedGlobalRole : std::uint32_t { Definition, Import };
struct CheckedGlobalBinding final {
    CheckedGlobalId id;
    CheckedGlobalRole role = CheckedGlobalRole::Definition;
    friend bool operator==(const CheckedGlobalBinding&, const CheckedGlobalBinding&) = default;
};

} // namespace vj::engine::cpp
