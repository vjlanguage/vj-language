#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
#include "vj/parser/ast_program_impl.hpp"

#include <cstring>

template <typename T>
static T* ast_program_alloc_node(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) {
        memset(node, 0, sizeof(T));
    }
    return node;
}

namespace vj::parser {

#define ALLOC_NODE(arena, type) ast_program_alloc_node<type>(arena)

ASTProgram* ast_program_create_impl(Arena* arena) {
    ASTProgram* prog = ALLOC_NODE(arena, ASTProgram);
    if (!prog) {
        return nullptr;
    }
    prog->module_comments = {};
    prog->declarations = nullptr;
    prog->statements = nullptr;
    prog->imports = nullptr;
    prog->exports = nullptr;
    prog->decl_count = 0;
    prog->stmt_count = 0;
    prog->import_count = 0;
    prog->export_count = 0;
    return prog;
}

void ast_program_add_decl_impl(ASTProgram* prog, ASTDecl* decl, Arena* arena) {
    size_t const new_count = prog->decl_count + 1;
    ASTDecl** new_decls = static_cast<ASTDecl**>(arena_alloc(arena, new_count * sizeof(ASTDecl*)));
    if (!new_decls) return;
    if (prog->declarations) {
        memcpy(reinterpret_cast<void*>(new_decls), reinterpret_cast<const void*>(prog->declarations),
               prog->decl_count * sizeof(ASTDecl*));
    }
    new_decls[prog->decl_count] = decl;
    prog->declarations = new_decls;
    prog->decl_count = new_count;
}

void ast_program_add_stmt_impl(ASTProgram* prog, ASTStmt* stmt, Arena* arena) {
    size_t const new_count = prog->stmt_count + 1;
    ASTStmt** new_stmts = static_cast<ASTStmt**>(arena_alloc(arena, new_count * sizeof(ASTStmt*)));
    if (!new_stmts) return;
    if (prog->statements) {
        memcpy(reinterpret_cast<void*>(new_stmts), reinterpret_cast<const void*>(prog->statements),
               prog->stmt_count * sizeof(ASTStmt*));
    }
    new_stmts[prog->stmt_count] = stmt;
    prog->statements = new_stmts;
    prog->stmt_count = new_count;
}

void ast_program_add_import_impl(ASTProgram* prog, VJImportDecl* import, Arena* arena) {
    size_t const new_count = prog->import_count + 1;
    VJImportDecl** new_imports =
        static_cast<VJImportDecl**>(arena_alloc(arena, new_count * sizeof(VJImportDecl*)));
    if (!new_imports) return;
    if (prog->imports) {
        memcpy(reinterpret_cast<void*>(new_imports), reinterpret_cast<const void*>(prog->imports),
               prog->import_count * sizeof(VJImportDecl*));
    }
    new_imports[prog->import_count] = import;
    prog->imports = new_imports;
    prog->import_count = new_count;
}

void ast_program_add_export_impl(ASTProgram* prog, VJExportDecl* export_decl, Arena* arena) {
    size_t const new_count = prog->export_count + 1;
    VJExportDecl** new_exports =
        static_cast<VJExportDecl**>(arena_alloc(arena, new_count * sizeof(VJExportDecl*)));
    if (!new_exports) return;
    if (prog->exports) {
        memcpy(reinterpret_cast<void*>(new_exports), reinterpret_cast<const void*>(prog->exports),
               prog->export_count * sizeof(VJExportDecl*));
    }
    new_exports[prog->export_count] = export_decl;
    prog->exports = new_exports;
    prog->export_count = new_count;
}

ASTDecl* ast_import_decl_impl(Arena* arena, VJImportDecl* import, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_IMPORT;
    decl->location = loc.to_legacy();
    decl->end_location = loc.to_legacy();
    decl->as.import = import;
    return decl;
}

ASTDecl* ast_export_decl_impl(Arena* arena, VJExportDecl* export_decl, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_EXPORT;
    decl->location = loc.to_legacy();
    decl->end_location = loc.to_legacy();
    decl->as.export_decl = export_decl;
    return decl;
}

#undef ALLOC_NODE

}  // namespace vj::parser
