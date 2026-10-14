/**
 * @file ast_compare.hpp
 * @brief AST Comparison Utilities for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This header provides utilities for comparing AST nodes for equality.
 * Useful for testing, optimization passes, and detecting duplicate code.
 */

#ifndef VJ_AST_COMPARE_HPP
#define VJ_AST_COMPARE_HPP

#include "ast.hpp"
#include <stdbool.h>

// ============================================================================
// Comparison Options
// ============================================================================

/**
 * @brief Flags to control comparison behavior
 */
enum class ASTCompareFlags : unsigned char {
    AST_CMP_DEFAULT          = 0,       // Exact structural comparison
    AST_CMP_IGNORE_LOCATION  = 1 << 0,  // Ignore source location
    AST_CMP_IGNORE_PARENS    = 1 << 1,  // Treat (x) same as x
    AST_CMP_IGNORE_TYPES     = 1 << 2,  // Ignore type annotations
    AST_CMP_IGNORE_LOCATION_AND_PARENS = 3,
};

[[nodiscard]] constexpr bool ast_compare_flag_set(ASTCompareFlags flags,
                                                   ASTCompareFlags flag) noexcept {
    return (static_cast<unsigned char>(flags) & static_cast<unsigned char>(flag)) != 0;
}

/**
 * @brief Result of comparison with detailed information
 */
struct ASTCompareResult {
    bool equal;                 // True if nodes are equal
    const char* reason;         // Description if not equal (NULL if equal)
    const void* node_a;         // First differing node (NULL if equal)
    const void* node_b;         // Second differing node (NULL if equal)
    size_t depth;               // Depth where difference was found
};

// ============================================================================
// Expression Comparison
// ============================================================================

/**
 * @brief Compare two expressions for structural equality
 * @param a First expression
 * @param b Second expression
 * @param flags Comparison flags
 * @return true if expressions are equal
 */
bool ast_expr_equal(const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags);

/**
 * @brief Compare expressions with detailed result
 * @param a First expression
 * @param b Second expression
 * @param flags Comparison flags
 * @return Detailed comparison result
 */
ASTCompareResult ast_expr_compare(const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags);

// ============================================================================
// Statement Comparison
// ============================================================================

/**
 * @brief Compare two statements for structural equality
 * @param a First statement
 * @param b Second statement
 * @param flags Comparison flags
 * @return true if statements are equal
 */
bool ast_stmt_equal(const ASTStmt* a, const ASTStmt* b, ASTCompareFlags flags);

/**
 * @brief Compare statements with detailed result
 * @param a First statement
 * @param b Second statement
 * @param flags Comparison flags
 * @return Detailed comparison result
 */
ASTCompareResult ast_stmt_compare(const ASTStmt* a, const ASTStmt* b, ASTCompareFlags flags);

// ============================================================================
// Declaration Comparison
// ============================================================================

/**
 * @brief Compare two declarations for structural equality
 * @param a First declaration
 * @param b Second declaration
 * @param flags Comparison flags
 * @return true if declarations are equal
 */
bool ast_decl_equal(const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags);

/**
 * @brief Compare declarations with detailed result
 * @param a First declaration
 * @param b Second declaration
 * @param flags Comparison flags
 * @return Detailed comparison result
 */
ASTCompareResult ast_decl_compare(const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags);

// ============================================================================
// Program Comparison
// ============================================================================

/**
 * @brief Compare two programs for structural equality
 * @param a First program
 * @param b Second program
 * @param flags Comparison flags
 * @return true if programs are equal
 */
bool ast_program_equal(const ASTProgram* a, const ASTProgram* b, ASTCompareFlags flags);

/**
 * @brief Compare programs with detailed result
 * @param a First program
 * @param b Second program
 * @param flags Comparison flags
 * @return Detailed comparison result
 */
ASTCompareResult ast_program_compare(const ASTProgram* a, const ASTProgram* b, ASTCompareFlags flags);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Compare two parameter lists
 * @param a First parameter array
 * @param count_a Number of parameters in first array
 * @param b Second parameter array
 * @param count_b Number of parameters in second array
 * @param flags Comparison flags
 * @return true if parameter lists are equal
 */
bool ast_params_equal(const ASTParam* a, size_t count_a,
                      const ASTParam* b, size_t count_b,
                      ASTCompareFlags flags);

/**
 * @brief Compare source locations
 * @param a First location
 * @param b Second location
 * @return true if locations are equal
 */
bool ast_location_equal(Location a, Location b);

/**
 * @brief Create a successful comparison result
 * @return Result indicating equality
 */
ASTCompareResult ast_compare_result_equal(void);

/**
 * @brief Create a failure comparison result
 * @param reason Description of difference
 * @param node_a First differing node
 * @param node_b Second differing node
 * @param depth Depth where difference was found
 * @return Result indicating inequality
 */
ASTCompareResult ast_compare_result_diff(
    const char* reason,
    const void* node_a,
    const void* node_b,
    size_t depth
);

#endif // VJ_AST_COMPARE_H
