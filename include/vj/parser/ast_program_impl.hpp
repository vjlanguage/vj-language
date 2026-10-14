#pragma once

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTProgram* ast_program_create_impl(Arena* arena);
void ast_program_add_decl_impl(ASTProgram* prog, ASTDecl* decl, Arena* arena);
void ast_program_add_stmt_impl(ASTProgram* prog, ASTStmt* stmt, Arena* arena);
void ast_program_add_import_impl(ASTProgram* prog, VJImportDecl* import, Arena* arena);
void ast_program_add_export_impl(ASTProgram* prog, VJExportDecl* export_decl, Arena* arena);
ASTDecl* ast_import_decl_impl(Arena* arena, VJImportDecl* import, ParserTokenLocation loc);
ASTDecl* ast_export_decl_impl(Arena* arena, VJExportDecl* export_decl, ParserTokenLocation loc);

}  // namespace vj::parser
