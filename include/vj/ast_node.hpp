#pragma once
/**
 * @file ast_node.hpp
 * @brief C++20 type-safe AST node wrapper using std::variant (Phase 4 migration)
 *
 * Provides a C++20 API over the C AST structs for use in new C++ components
 * (semantic analyzer rewrite, diagnostics, pretty printer, etc.).
 *
 * Design constraints:
 *   - Does NOT change any C struct layout (headers remain ABI-stable).
 *   - Wrapper types hold non-owning pointers into arena-allocated C nodes.
 *   - Visitor support via std::visit and overloaded pattern.
 *
 * Usage:
 * @code
 * #include "vj/ast_node.hpp"
 * using namespace vj::ast;
 *
 * void walk(ASTNodeRef node) {
 *     vj::ast::visit(node, vj::overloaded{
 *         [](ExprRef e) { // handle expression },
 *         [](StmtRef s) { // handle statement  },
 *         [](DeclRef d) { // handle declaration},
 *     });
 * }
 * @endcode
 */

#include "vj/ast.hpp"
#include <cstdint>
#include <variant>
#include <string_view>
#include <cassert>

namespace vj {

// ============================================================================
// Overloaded helper (C++20 deduction guide shorthand)
// ============================================================================

/**
 * @brief Constructs an overloaded visitor from a set of lambdas.
 *
 * @code
 * std::visit(vj::overloaded{
 *     [](int i)  { ... },
 *     [](float f){ ... },
 * }, my_variant);
 * @endcode
 */
template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};
// Deduction guide (C++17/20):
template <class... Ts>
overloaded(Ts...) -> overloaded<Ts...>;

// ============================================================================
// Non-owning typed node references
// ============================================================================

namespace ast {

using enum ASTExprType;
using enum ASTStmtType;
using enum ASTDeclType;

/** Non-owning reference to a C ASTExpr node. */
struct ExprRef {
    ASTExpr* ptr{};
    [[nodiscard]] ASTExprType type() const noexcept {
        return ptr->type;
    }
    [[nodiscard]] bool valid() const noexcept {
        return ptr != nullptr;
    }
    explicit operator bool() const noexcept {
        return valid();
    }
};

/** Non-owning reference to a C ASTStmt node. */
struct StmtRef {
    ASTStmt* ptr{};
    [[nodiscard]] ASTStmtType type() const noexcept {
        return ptr->type;
    }
    [[nodiscard]] bool valid() const noexcept {
        return ptr != nullptr;
    }
    explicit operator bool() const noexcept {
        return valid();
    }
};

/** Non-owning reference to a C ASTDecl node. */
struct DeclRef {
    ASTDecl* ptr{};
    [[nodiscard]] ASTDeclType type() const noexcept {
        return ptr->type;
    }
    [[nodiscard]] bool valid() const noexcept {
        return ptr != nullptr;
    }
    explicit operator bool() const noexcept {
        return valid();
    }
};

/**
 * @brief Discriminated union of any AST node reference.
 *
 * Use `vj::ast::visit(node_ref, visitor)` to dispatch on the active kind,
 * or `std::holds_alternative<ExprRef>(node_ref)` for direct type tests.
 */
using ASTNodeRef = std::variant<ExprRef, StmtRef, DeclRef>;

// ============================================================================
// Constructors from C pointers
// ============================================================================

[[nodiscard]] inline ExprRef expr(ASTExpr* p) noexcept {
    return ExprRef{p};
}
[[nodiscard]] inline StmtRef stmt(ASTStmt* p) noexcept {
    return StmtRef{p};
}
[[nodiscard]] inline DeclRef decl(ASTDecl* p) noexcept {
    return DeclRef{p};
}

// Note: ASTNode is an opaque forward-declaration in ast.hpp with no public
// struct body.  Use expr(), stmt(), and decl() constructors instead.

// ============================================================================
// Visitor dispatch
// ============================================================================

/**
 * @brief Apply a visitor to an ASTNodeRef.
 *
 * @param node  Node to visit.
 * @param vis   Callable(s).  Must handle ExprRef, StmtRef, and DeclRef.
 * @return Result of calling vis with the active alternative.
 */
template <typename Visitor>
decltype(auto) visit(ASTNodeRef node, Visitor&& vis) {
    return std::visit(std::forward<Visitor>(vis), node);
}

// ============================================================================
// Typed node accessors (convenience wrappers around C union fields)
// ============================================================================

// ---- Expressions -----------------------------------------------------------

[[nodiscard]] inline std::string_view expr_identifier(ExprRef e) noexcept {
    assert(e.type() == EXPR_IDENTIFIER);
    const char* n = e.ptr->as.identifier.name;
    return n ? n : "";
}

[[nodiscard]] inline int64_t expr_integer(ExprRef e) noexcept {
    assert(e.type() == EXPR_INTEGER);
    return e.ptr->as.integer_lit.value;
}

[[nodiscard]] inline double expr_float(ExprRef e) noexcept {
    assert(e.type() == EXPR_FLOAT);
    return e.ptr->as.float_lit.value;
}

[[nodiscard]] inline std::string_view expr_string(ExprRef e) noexcept {
    assert(e.type() == EXPR_STRING);
    const char* v = e.ptr->as.string_lit.value;
    return v ? v : "";
}

[[nodiscard]] inline bool expr_bool(ExprRef e) noexcept {
    assert(e.type() == EXPR_BOOL);
    return e.ptr->as.bool_lit.value;
}

// ---- Declarations ----------------------------------------------------------

[[nodiscard]] inline std::string_view decl_function_name(DeclRef d) noexcept {
    assert(d.type() == DECL_FUNCTION);
    const char* n = d.ptr->as.func.name;
    return n ? n : "";
}

[[nodiscard]] inline std::string_view decl_variable_name(DeclRef d) noexcept {
    assert(d.type() == DECL_VARIABLE);
    const char* n = d.ptr->as.var.name;
    return n ? n : "";
}

}  // namespace ast
}  // namespace vj
