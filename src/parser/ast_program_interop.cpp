#include "vj/ast.hpp"
#include "vj/parser/ast_program_impl.hpp"

ASTProgram* ast_program_create(Arena* arena) { return vj::parser::ast_program_create_impl(arena); }
void ast_program_add_decl(ASTProgram* prog, ASTDecl* decl, Arena* arena) {
    vj::parser::ast_program_add_decl_impl(prog, decl, arena);
}
void ast_program_add_stmt(ASTProgram* prog, ASTStmt* stmt, Arena* arena) {
    vj::parser::ast_program_add_stmt_impl(prog, stmt, arena);
}
void ast_program_add_import(ASTProgram* prog, VJImportDecl* import, Arena* arena) {
    vj::parser::ast_program_add_import_impl(prog, import, arena);
}
void ast_program_add_export(ASTProgram* prog, VJExportDecl* export_decl, Arena* arena) {
    vj::parser::ast_program_add_export_impl(prog, export_decl, arena);
}
ASTDecl* ast_import_decl(Arena* arena, VJImportDecl* import, Location loc) {
    return vj::parser::ast_import_decl_impl(
        arena, import, vj::parser::ParserTokenLocation::from_legacy(loc));
}
ASTDecl* ast_export_decl(Arena* arena, VJExportDecl* export_decl, Location loc) {
    return vj::parser::ast_export_decl_impl(
        arena, export_decl, vj::parser::ParserTokenLocation::from_legacy(loc));
}
