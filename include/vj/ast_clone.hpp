/**
 * @file ast_clone.hpp
 * @brief AST Cloning Utilities for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This header provides utilities for deep-copying AST nodes.
 * Useful for AST transformations, optimization passes, and code generation.
 */

#ifndef VJ_AST_CLONE_HPP
#define VJ_AST_CLONE_HPP

#include "ast.hpp"
#include "vj/arena.hpp"

// ============================================================================
// Clone Options
// ============================================================================

/**
 * @brief Flags to control cloning behavior
 */
enum class ASTCloneFlags : unsigned char {
    AST_CLONE_DEFAULT       = 0,        // Deep copy everything
    AST_CLONE_SHARE_STRINGS = 1 << 0,   // Share string pointers instead of copying
    AST_CLONE_RESET_LOCATION = 1 << 1,  // Reset location to zero
};

[[nodiscard]] constexpr bool ast_clone_flag_set(ASTCloneFlags flags,
                                                 ASTCloneFlags flag) noexcept {
    return (static_cast<unsigned char>(flags) & static_cast<unsigned char>(flag)) != 0;
}

// ============================================================================
// Expression Cloning
// ============================================================================

/**
 * @brief Deep clone an expression node
 * @param arena Arena to allocate the clone in
 * @param expr Expression to clone (can be NULL)
 * @param flags Clone options
 * @return New cloned expression, or NULL if input was NULL
 */
ASTExpr* ast_clone_expr(Arena* arena, const ASTExpr* expr, ASTCloneFlags flags);

// ============================================================================
// Statement Cloning
// ============================================================================

/**
 * @brief Deep clone a statement node
 * @param arena Arena to allocate the clone in
 * @param stmt Statement to clone (can be NULL)
 * @param flags Clone options
 * @return New cloned statement, or NULL if input was NULL
 */
ASTStmt* ast_clone_stmt(Arena* arena, const ASTStmt* stmt, ASTCloneFlags flags);

// ============================================================================
// Declaration Cloning
// ============================================================================

/**
 * @brief Deep clone a declaration node
 * @param arena Arena to allocate the clone in
 * @param decl Declaration to clone (can be NULL)
 * @param flags Clone options
 * @return New cloned declaration, or NULL if input was NULL
 */
ASTDecl* ast_clone_decl(Arena* arena, const ASTDecl* decl, ASTCloneFlags flags);

// ============================================================================
// Program Cloning
// ============================================================================

/**
 * @brief Deep clone an entire program
 * @param arena Arena to allocate the clone in
 * @param program Program to clone (can be NULL)
 * @param flags Clone options
 * @return New cloned program, or NULL if input was NULL
 */
ASTProgram* ast_clone_program(Arena* arena, const ASTProgram* program, ASTCloneFlags flags);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Clone an array of parameters
 * @param arena Arena to allocate in
 * @param params Parameter array to clone
 * @param count Number of parameters
 * @param flags Clone options
 * @return New cloned parameter array
 */
ASTParam* ast_clone_params(Arena* arena, const ASTParam* params, size_t count, ASTCloneFlags flags);

/**
 * @brief Clone a string into the arena
 * @param arena Arena to allocate in
 * @param str String to clone
 * @param length Length of string
 * @param flags Clone options
 * @return Cloned string or original if SHARE_STRINGS flag is set
 */
const char* ast_clone_string(Arena* arena, const char* str, size_t length, ASTCloneFlags flags);

#endif // VJ_AST_CLONE_H
