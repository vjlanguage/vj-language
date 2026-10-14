#pragma once

#include <functional>

#include "vj/ast_visitor.hpp"

namespace vj::parser {

/**
 * C++20 visitor facade with callbacks that do not expose the legacy void*
 * context parameter. The underlying ASTVisitor remains the ABI-compatible
 * traversal engine; this adapter keeps the conversion at one explicit
 * boundary.
 */
class ASTVisitorAdapter {
  public:
    using ExprCallback = std::function<ASTVisitorResult(ASTExpr*)>;
    using StmtCallback = std::function<ASTVisitorResult(ASTStmt*)>;
    using DeclCallback = std::function<ASTVisitorResult(ASTDecl*)>;

    ASTVisitorAdapter() { ast_visitor_init(&visitor_); }

    ASTVisitorAdapter(ASTVisitorAdapter const&) = delete;
    ASTVisitorAdapter& operator=(ASTVisitorAdapter const&) = delete;
    ASTVisitorAdapter(ASTVisitorAdapter&&) = delete;
    ASTVisitorAdapter& operator=(ASTVisitorAdapter&&) = delete;

    void set_order(ASTVisitorOrder order) noexcept { visitor_.order = order; }

    void set_expr_callback(ExprCallback callback) {
        visitor_.visit_expr = [callback = std::move(callback)](ASTExpr* expr, void*) {
            return callback ? callback(expr) : ASTVisitorResult::AST_VISIT_CONTINUE;
        };
    }

    void set_stmt_callback(StmtCallback callback) {
        visitor_.visit_stmt = [callback = std::move(callback)](ASTStmt* stmt, void*) {
            return callback ? callback(stmt) : ASTVisitorResult::AST_VISIT_CONTINUE;
        };
    }

    void set_stmt_post_callback(StmtCallback callback) {
        visitor_.visit_stmt_post = [callback = std::move(callback)](ASTStmt* stmt, void*) {
            return callback ? callback(stmt) : ASTVisitorResult::AST_VISIT_CONTINUE;
        };
    }

    void set_decl_callback(DeclCallback callback) {
        visitor_.visit_decl = [callback = std::move(callback)](ASTDecl* decl, void*) {
            return callback ? callback(decl) : ASTVisitorResult::AST_VISIT_CONTINUE;
        };
    }

    void set_decl_post_callback(DeclCallback callback) {
        visitor_.visit_decl_post = [callback = std::move(callback)](ASTDecl* decl, void*) {
            return callback ? callback(decl) : ASTVisitorResult::AST_VISIT_CONTINUE;
        };
    }

    [[nodiscard]] ASTVisitorResult visit_program(ASTProgram* program) const {
        return ast_visitor_visit_program(&visitor_, program, nullptr);
    }

  private:
    ASTVisitor visitor_{};
};

}  // namespace vj::parser
