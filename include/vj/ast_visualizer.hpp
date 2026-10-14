/**
 * @file ast_visualizer.hpp
 * @brief AST visualization tools for vjlanguage
 *
 * This header declares functions for visualizing Abstract Syntax Trees
 * in various formats: text tree, DOT (Graphviz), and JSON.
 */

#ifndef VJ_AST_VISUALIZER_HPP
#define VJ_AST_VISUALIZER_HPP

#include "vj/ast.hpp"
#include <stdio.h>
#include <stdbool.h>

// ============================================================================
// Visualization Options
// ============================================================================

/**
 * Output format for AST visualization.
 */
enum class ASTVisFormat : unsigned char {
    AST_VIS_TEXT,       // Indented text tree (human-readable)
    AST_VIS_DOT,        // Graphviz DOT format
    AST_VIS_JSON,       // JSON format (for web tools)
    AST_VIS_COMPACT     // Compact single-line format
};

/**
 * Options for AST visualization.
 */
struct ASTVisOptions {
    ASTVisFormat format;        // Output format
    bool show_locations;        // Include source locations
    bool show_types;            // Include type information (if available)
    bool colorize;              // Use ANSI colors (for terminal)
    int indent_width;           // Spaces per indent level (default: 2)
    int max_depth;              // Maximum depth to show (-1 for unlimited)
    bool show_empty;            // Show empty/null nodes
};

/**
 * Get default visualization options.
 */
ASTVisOptions ast_vis_default_options(void);

// ============================================================================
// Main Visualization Functions
// ============================================================================

/**
 * Visualize an entire program AST.
 *
 * @param program The program to visualize
 * @param output Output stream (e.g., stdout, file)
 * @param options Visualization options
 */
void ast_visualize_program(const ASTProgram* program, FILE* output,
                           const ASTVisOptions* options);

/**
 * Visualize a single expression.
 *
 * @param expr The expression to visualize
 * @param output Output stream
 * @param options Visualization options
 */
void ast_visualize_expr(const ASTExpr* expr, FILE* output,
                        const ASTVisOptions* options);

/**
 * Visualize a single statement.
 *
 * @param stmt The statement to visualize
 * @param output Output stream
 * @param options Visualization options
 */
void ast_visualize_stmt(const ASTStmt* stmt, FILE* output,
                        const ASTVisOptions* options);

/**
 * Visualize a single declaration.
 *
 * @param decl The declaration to visualize
 * @param output Output stream
 * @param options Visualization options
 */
void ast_visualize_decl(const ASTDecl* decl, FILE* output,
                        const ASTVisOptions* options);

// ============================================================================
// String Output Functions
// ============================================================================

/**
 * Visualize program AST to a string buffer.
 * Caller is responsible for freeing the returned string.
 *
 * @param program The program to visualize
 * @param options Visualization options
 * @return Newly allocated string, or NULL on error
 */
char* ast_visualize_to_string(const ASTProgram* program,
                              const ASTVisOptions* options);

// ============================================================================
// Convenience Functions
// ============================================================================

/**
 * Print AST as text tree to stdout.
 */
void ast_print_tree(const ASTProgram* program);

/**
 * Print AST in DOT format to stdout.
 */
void ast_print_dot(const ASTProgram* program);

/**
 * Print AST in JSON format to stdout.
 */
void ast_print_json(const ASTProgram* program);

/**
 * Write DOT format to file for Graphviz visualization.
 *
 * @param program The program to visualize
 * @param filename Output filename (e.g., "ast.dot")
 * @return true on success, false on error
 */
bool ast_write_dot_file(const ASTProgram* program, const char* filename);

/**
 * Write JSON format to file.
 *
 * @param program The program to visualize
 * @param filename Output filename (e.g., "ast.json")
 * @return true on success, false on error
 */
bool ast_write_json_file(const ASTProgram* program, const char* filename);

#endif // VJ_AST_VISUALIZER_H
