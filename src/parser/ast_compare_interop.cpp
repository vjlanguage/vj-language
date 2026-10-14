#include "vj/ast_compare.hpp"
#include "vj/parser/ast_compare_impl.hpp"

ASTCompareResult ast_compare_result_equal(void) {
    return vj::parser::ast_compare_result_equal_impl();
}

ASTCompareResult ast_compare_result_diff(const char* reason, const void* node_a,
                                         const void* node_b, size_t depth) {
    return vj::parser::ast_compare_result_diff_impl(reason, node_a, node_b,
                                                    depth);
}

bool ast_location_equal(Location a, Location b) {
    return vj::parser::ast_location_equal_impl(
        vj::parser::ParserTokenLocation::from_legacy(a),
        vj::parser::ParserTokenLocation::from_legacy(b));
}

bool ast_params_equal(const ASTParam* a, size_t count_a, const ASTParam* b,
                      size_t count_b, ASTCompareFlags flags) {
    return vj::parser::ast_params_equal_impl(a, count_a, b, count_b, flags);
}

bool ast_expr_equal(const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags) {
    return vj::parser::ast_expr_equal_impl(a, b, flags);
}

ASTCompareResult ast_expr_compare(const ASTExpr* a, const ASTExpr* b,
                                  ASTCompareFlags flags) {
    return vj::parser::ast_expr_compare_impl(a, b, flags);
}

bool ast_stmt_equal(const ASTStmt* a, const ASTStmt* b, ASTCompareFlags flags) {
    return vj::parser::ast_stmt_equal_impl(a, b, flags);
}

ASTCompareResult ast_stmt_compare(const ASTStmt* a, const ASTStmt* b,
                                  ASTCompareFlags flags) {
    return vj::parser::ast_stmt_compare_impl(a, b, flags);
}

bool ast_decl_equal(const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags) {
    return vj::parser::ast_decl_equal_impl(a, b, flags);
}

ASTCompareResult ast_decl_compare(const ASTDecl* a, const ASTDecl* b,
                                  ASTCompareFlags flags) {
    return vj::parser::ast_decl_compare_impl(a, b, flags);
}

bool ast_program_equal(const ASTProgram* a, const ASTProgram* b,
                       ASTCompareFlags flags) {
    return vj::parser::ast_program_equal_impl(a, b, flags);
}

ASTCompareResult ast_program_compare(const ASTProgram* a, const ASTProgram* b,
                                     ASTCompareFlags flags) {
    return vj::parser::ast_program_compare_impl(a, b, flags);
}
