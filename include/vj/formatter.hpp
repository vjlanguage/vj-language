/**
 * @file formatter.hpp
 * @brief VJ Language Code Formatter API
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#ifndef VJ_FORMATTER_HPP
#define VJ_FORMATTER_HPP

#include "ast.hpp"
#include "vj/arena.hpp"
#include <stddef.h>
#include <stdbool.h>

// ============================================================================
// Formatter Configuration
// ============================================================================

/**
 * @brief Formatter configuration options
 */
struct VjFormatterConfig {
    // Indentation
    size_t indent_size;             // Number of spaces per indent level (default: 4)
    bool use_tabs;                  // Use tabs instead of spaces (default: false)
    
    // Line width
    size_t max_line_width;          // Maximum line width (default: 100)
    
    // Spacing
    bool space_before_paren;        // Space before ( in function calls (default: false)
    bool space_after_comma;         // Space after commas (default: true)
    bool space_around_operators;    // Spaces around binary operators (default: true)
    
    // Braces
    bool brace_same_line;           // Opening brace on same line (default: true)
    bool space_before_brace;        // Space before { (default: true)
    
    // Blank lines
    size_t blank_lines_between_decls;   // Blank lines between top-level declarations (default: 1)
    size_t blank_lines_in_functions;    // Max consecutive blank lines in functions (default: 1)
    
    // Trailing
    bool trailing_comma;            // Add trailing comma in multi-line lists (default: true)
    bool trim_trailing_whitespace;  // Remove trailing whitespace (default: true)
    
    // Final newline
    bool insert_final_newline;      // Ensure file ends with newline (default: true)
};

/**
 * @brief Formatter output buffer
 */
struct VjFormatterBuffer {
    char* data;
    size_t length;
    size_t capacity;
    Arena* arena;
};

/**
 * @brief Formatter instance
 */
struct VjFormatter;

// ============================================================================
// Formatter API
// ============================================================================

/**
 * @brief Create a new formatter with default configuration
 * @param arena Memory arena for allocations
 * @return Formatter instance or NULL on error
 */
VjFormatter* vj_formatter_create(Arena* arena);

/**
 * @brief Create a formatter with custom configuration
 * @param arena Memory arena for allocations
 * @param config Configuration options
 * @return Formatter instance or NULL on error
 */
VjFormatter* vj_formatter_create_with_config(Arena* arena, const VjFormatterConfig* config);

/**
 * @brief Get default formatter configuration
 * @return Default configuration
 */
VjFormatterConfig vj_formatter_default_config(void);

/**
 * @brief Load formatter configuration from file
 * @param filepath Path to config file (.vjfmt.toml)
 * @param arena Arena for allocations
 * @return Configuration or default config if file doesn't exist
 */
VjFormatterConfig vj_formatter_load_config(const char* filepath, Arena* arena);

/**
 * @brief Format an entire AST program
 * @param formatter Formatter instance
 * @param program AST program declarations to format
 * @param count Number of declarations
 * @param source Original source code (for preserving literal formats, can be NULL)
 * @return Formatted source code as string (arena-allocated)
 */
const char* vj_formatter_format_program(VjFormatter* fmt, ASTDecl** program, size_t count, const char* source);

/** Format a complete program, preserving top-level declaration/statement order. */
const char* vj_formatter_format_ast_program(VjFormatter* fmt, ASTProgram* program,
                                            const char* source);

/**
 * @brief Format a single declaration
 * @param formatter Formatter instance
 * @param decl Declaration to format
 * @return Formatted source code as string (arena-allocated)
 */
const char* vj_formatter_format_decl(VjFormatter* fmt, ASTDecl* decl);

/**
 * @brief Format a single statement
 * @param formatter Formatter instance
 * @param stmt Statement to format
 * @return Formatted source code as string (arena-allocated)
 */
const char* vj_formatter_format_stmt(VjFormatter* fmt, ASTStmt* stmt);

/**
 * @brief Format a single expression
 * @param formatter Formatter instance
 * @param expr Expression to format
 * @return Formatted source code as string (arena-allocated)
 */
const char* vj_formatter_format_expr(VjFormatter* fmt, ASTExpr* expr);

/**
 * @brief Check if source code needs formatting
 * @param formatter Formatter instance
 * @param source Original source code
 * @param formatted Formatted source code
 * @return true if source differs from formatted version
 */
bool vj_formatter_needs_formatting(const char* source, const char* formatted);

/**
 * @brief Compute diff between original and formatted code
 * @param arena Arena for allocations
 * @param original Original source code
 * @param formatted Formatted source code
 * @return Diff as string (arena-allocated), or NULL if no difference
 */
const char* vj_formatter_diff(Arena* arena, const char* original, const char* formatted);

#endif // VJ_FORMATTER_H
