#pragma once

#include <cstdint>
#include <functional>

struct CheckedTypedBody;

// A compiler-local identity borrowing the retained immutable body, never an AST
// address. Each concrete instance owns its placement map for these same keys.
struct CheckedLambdaIdentity final {
    const CheckedTypedBody* owner = nullptr;
    std::uint32_t expression = UINT32_MAX;
    explicit operator bool() const noexcept { return owner && expression != UINT32_MAX; }
    bool operator==(const CheckedLambdaIdentity&) const = default;
};
struct CheckedLambdaIdentityHash final {
    std::size_t operator()(const CheckedLambdaIdentity& value) const noexcept {
        return std::hash<const void*>{}(value.owner) ^ (std::hash<std::uint32_t>{}(value.expression) << 1);
    }
};
