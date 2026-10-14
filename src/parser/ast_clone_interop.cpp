#include "vj/ast_clone.hpp"
#include "vj/parser/ast_clone_impl.hpp"

ASTExpr* ast_clone_expr(Arena* arena, const ASTExpr* expr, ASTCloneFlags flags) {
    return vj::parser::ast_clone_expr_impl(arena, expr, flags);
}

ASTStmt* ast_clone_stmt(Arena* arena, const ASTStmt* stmt, ASTCloneFlags flags) {
    return vj::parser::ast_clone_stmt_impl(arena, stmt, flags);
}

ASTDecl* ast_clone_decl(Arena* arena, const ASTDecl* decl, ASTCloneFlags flags) {
    return vj::parser::ast_clone_decl_impl(arena, decl, flags);
}

ASTProgram* ast_clone_program(Arena* arena, const ASTProgram* program,
                              ASTCloneFlags flags) {
    return vj::parser::ast_clone_program_impl(arena, program, flags);
}

ASTParam* ast_clone_params(Arena* arena, const ASTParam* params, size_t count,
                           ASTCloneFlags flags) {
    return vj::parser::ast_clone_params_impl(arena, params, count, flags);
}

const char* ast_clone_string(Arena* arena, const char* str, size_t length,
                             ASTCloneFlags flags) {
    return vj::parser::ast_clone_string_impl(arena, str, length, flags);
}
