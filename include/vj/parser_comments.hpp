#ifndef VJ_PARSER_COMMENTS_HPP
#define VJ_PARSER_COMMENTS_HPP

#include "vj/arena.hpp"
#include "vj/ast.hpp"

void comment_trivia_init(CommentTrivia* trivia);
void ast_attach_comments(ASTDecl** decls, size_t decl_count, const char* source, Arena* arena);
void ast_attach_program_comments(ASTProgram* program, const char* source, Arena* arena);
void ast_collect_module_comments(CommentTrivia* comments, const char* source, Arena* arena);

#endif
