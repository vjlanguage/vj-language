#pragma once

#include "vj/ast_compare.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTCompareResult ast_compare_result_equal_impl(void);
ASTCompareResult ast_compare_result_diff_impl(const char* reason,
                                              const void* node_a,
                                              const void* node_b, size_t depth);
bool ast_location_equal_impl(ParserTokenLocation a, ParserTokenLocation b);
bool ast_params_equal_impl(const ASTParam* a, size_t count_a,
                           const ASTParam* b, size_t count_b,
                           ASTCompareFlags flags);
bool ast_expr_equal_impl(const ASTExpr* a, const ASTExpr* b,
                         ASTCompareFlags flags);
ASTCompareResult ast_expr_compare_impl(const ASTExpr* a, const ASTExpr* b,
                                       ASTCompareFlags flags);
bool ast_stmt_equal_impl(const ASTStmt* a, const ASTStmt* b,
                         ASTCompareFlags flags);
ASTCompareResult ast_stmt_compare_impl(const ASTStmt* a, const ASTStmt* b,
                                       ASTCompareFlags flags);
bool ast_decl_equal_impl(const ASTDecl* a, const ASTDecl* b,
                         ASTCompareFlags flags);
ASTCompareResult ast_decl_compare_impl(const ASTDecl* a, const ASTDecl* b,
                                       ASTCompareFlags flags);
bool ast_program_equal_impl(const ASTProgram* a, const ASTProgram* b,
                            ASTCompareFlags flags);
ASTCompareResult ast_program_compare_impl(const ASTProgram* a,
                                          const ASTProgram* b,
                                          ASTCompareFlags flags);

}  // namespace vj::parser
