#pragma once

#include "vj/ast_clone.hpp"

namespace vj::parser {

ASTExpr* ast_clone_expr_impl(Arena* arena, const ASTExpr* expr, ASTCloneFlags flags);
ASTStmt* ast_clone_stmt_impl(Arena* arena, const ASTStmt* stmt, ASTCloneFlags flags);
ASTDecl* ast_clone_decl_impl(Arena* arena, const ASTDecl* decl, ASTCloneFlags flags);
ASTProgram* ast_clone_program_impl(Arena* arena, const ASTProgram* program,
                                   ASTCloneFlags flags);
ASTParam* ast_clone_params_impl(Arena* arena, const ASTParam* params, size_t count,
                                ASTCloneFlags flags);
const char* ast_clone_string_impl(Arena* arena, const char* str, size_t length,
                                  ASTCloneFlags flags);

}  // namespace vj::parser
