#pragma once

/**
 * @file ast_decl_view.hpp
 * @brief Typed C++20 views over AST declaration payloads.
 */

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

#include <cassert>
#include <string_view>
#include <type_traits>

namespace vj::parser {

/** Read-only view over a function declaration's canonical token fields. */
class FunctionDeclView final {
   public:
    explicit FunctionDeclView(const ASTDecl* declaration) noexcept : declaration_(declaration) {
        assert(declaration == nullptr || declaration->type == ASTDeclType::DECL_FUNCTION);
    }

    [[nodiscard]] bool valid() const noexcept {
        return declaration_ != nullptr && declaration_->type == ASTDeclType::DECL_FUNCTION;
    }

    [[nodiscard]] bool is_operator() const noexcept {
        return valid() && declaration_->as.func.is_operator;
    }

    [[nodiscard]] ASTTokenKind operator_token() const noexcept {
        return valid() ? declaration_->as.func.operator_token : ASTTokenKind::ERROR;
    }

    [[nodiscard]] std::string_view original_keyword() const noexcept {
        if (!valid() || !declaration_->as.func.original_keyword) return {};
        return {declaration_->as.func.original_keyword,
                declaration_->as.func.original_keyword_length};
    }

    [[nodiscard]] const ASTDecl* raw() const noexcept { return declaration_; }

   private:
    const ASTDecl* declaration_;
};

static_assert(std::is_trivially_copyable_v<FunctionDeclView>);

}  // namespace vj::parser

ASTDecl* ast_var_decl(Arena* arena, const char* name, size_t name_length,
                      ASTExpr* initializer, bool is_mutable,
                      vj::parser::ParserTokenLocation location);
ASTDecl* ast_func_decl(Arena* arena, const char* name, size_t name_length,
                       ASTParam* params, size_t param_count, ASTStmt* body,
                       const char* return_type, size_t return_type_length,
                       bool is_variadic, bool is_operator, ASTTokenKind operator_token,
                       const char* original_keyword, size_t original_keyword_length,
                       vj::parser::ParserTokenLocation location);
ASTDecl* ast_destruct_decl(Arena* arena, ASTPattern* pattern, ASTExpr* initializer,
                           bool is_mutable, vj::parser::ParserTokenLocation location);
