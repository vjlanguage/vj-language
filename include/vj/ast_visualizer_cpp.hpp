/**
 * @file ast_visualizer_cpp.hpp
 * @brief C++ extensions for AST visualization
 */

#pragma once

#include "vj/ast_visualizer.hpp"

#include <ostream>
#include <string>

namespace vj::parser {

/**
 * Convert AST program to a visualization string (C++20).
 */
std::string ast_to_string(const ASTProgram* program,
                          const ASTVisOptions& options = ast_vis_default_options());

/**
 * Convert single expression to a visualization string (C++20).
 */
std::string ast_expr_to_string(const ASTExpr* expr,
                               const ASTVisOptions& options = ast_vis_default_options());

/**
 * Convert single statement to a visualization string (C++20).
 */
std::string ast_stmt_to_string(const ASTStmt* stmt,
                               const ASTVisOptions& options = ast_vis_default_options());

/**
 * Convert single declaration to a visualization string (C++20).
 */
std::string ast_decl_to_string(const ASTDecl* decl,
                               const ASTVisOptions& options = ast_vis_default_options());

/**
 * Output stream operator for AST programs (C++20).
 */
std::ostream& operator<<(std::ostream& os, const ASTProgram& program);

/**
 * Output stream operator for expressions (C++20).
 */
std::ostream& operator<<(std::ostream& os, const ASTExpr& expr);

/**
 * Output stream operator for statements (C++20).
 */
std::ostream& operator<<(std::ostream& os, const ASTStmt& stmt);

/**
 * Output stream operator for declarations (C++20).
 */
std::ostream& operator<<(std::ostream& os, const ASTDecl& decl);

}  // namespace vj::parser
