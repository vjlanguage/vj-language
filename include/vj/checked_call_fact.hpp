#pragma once

#include "vj/ast.hpp"
#include <cstddef>
#include <functional>

struct Type;
struct Symbol;

// Immutable semantic fact published after a call has passed full argument and
// generic validation. The expression and target are borrowed from the checked
// AST/symbol owner; the containing semantic analyzer owns the vector.
struct CheckedCallFact {
    const ASTExpr* expression = nullptr;
    const ASTFuncDecl* caller = nullptr;
    const Symbol* target = nullptr;
    const Type* signature = nullptr;
};

struct CheckedCallFactKey final {
    const ASTExpr* expression = nullptr;
    const ASTFuncDecl* caller = nullptr;
    bool operator==(const CheckedCallFactKey& other) const noexcept {
        return expression == other.expression && caller == other.caller;
    }
};

struct CheckedCallFactKeyHash final {
    std::size_t operator()(const CheckedCallFactKey& key) const noexcept {
        std::size_t value = std::hash<const void*>{}(key.expression);
        value ^= std::hash<const void*>{}(key.caller) + (value << 6) + (value >> 2);
        return value;
    }
};
