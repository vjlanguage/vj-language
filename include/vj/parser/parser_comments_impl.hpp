#pragma once

#include "vj/parser_comments.hpp"

namespace vj::parser {

void comment_trivia_init_impl(CommentTrivia* trivia);
void ast_collect_module_comments_impl(CommentTrivia* comments, const char* source,
                                      Arena* arena);
void ast_attach_comments_impl(ASTDecl** decls, size_t decl_count,
                              const char* source, Arena* arena);
void ast_attach_program_comments_impl(ASTProgram* program, const char* source,
                                      Arena* arena);

}  // namespace vj::parser
