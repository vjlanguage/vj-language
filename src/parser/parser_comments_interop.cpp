#include "vj/parser_comments.hpp"
#include "vj/parser/parser_comments_impl.hpp"

void comment_trivia_init(CommentTrivia* trivia) {
    vj::parser::comment_trivia_init_impl(trivia);
}

void ast_collect_module_comments(CommentTrivia* comments, const char* source,
                                 Arena* arena) {
    vj::parser::ast_collect_module_comments_impl(comments, source, arena);
}

void ast_attach_comments(ASTDecl** decls, size_t decl_count, const char* source,
                         Arena* arena) {
    vj::parser::ast_attach_comments_impl(decls, decl_count, source, arena);
}

void ast_attach_program_comments(ASTProgram* program, const char* source,
                                 Arena* arena) {
    vj::parser::ast_attach_program_comments_impl(program, source, arena);
}
