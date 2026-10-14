/**
 * @file ast_visitor.hpp
 * @brief AST Visitor Pattern for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module implements the visitor pattern for traversing and transforming
 * Abstract Syntax Trees. It supports:
 * 
 * - Pre-order and post-order traversal
 * - Visitor callbacks for each node type
 * - User-defined context data
 * - Traversal control (continue, skip children, stop)
 * - Both read-only visiting and transforming visitors
 * 
 * @par Example Usage:
 * @code
 * // Define visitor callbacks
 * ASTVisitorResult visit_integer(ASTExpr* expr, void* ctx) {
 *     int* sum = (int*)ctx;
 *     *sum += expr->as.integer_lit.value;
 *     return AST_VISIT_CONTINUE;
 * }
 * 
 * // Create and configure visitor
 * ASTVisitor visitor;
 * ast_visitor_init(&visitor);
 * visitor.visit_integer = visit_integer;
 * 
 * // Visit the AST
 * int sum = 0;
 * ast_visitor_visit_expr(&visitor, expr, &sum);
 * @endcode
 */

#ifndef VJ_AST_VISITOR_HPP
#define VJ_AST_VISITOR_HPP

#include "ast.hpp"
#include <functional>
#include <stdbool.h>
#include <type_traits>
#include <utility>

// ============================================================================
// Visitor Result Types
// ============================================================================

/**
 * @brief Result returned by visitor callbacks to control traversal
 */
enum class ASTVisitorResult : unsigned char {
    AST_VISIT_CONTINUE,      // Continue normal traversal
    AST_VISIT_SKIP_CHILDREN, // Skip children of this node
    AST_VISIT_STOP,          // Stop traversal completely
    AST_VISIT_ERROR          // An error occurred
};

/**
 * @brief Traversal order for visiting nodes
 */
enum class ASTVisitorOrder : unsigned char {
    AST_VISIT_PRE_ORDER,     // Visit parent before children (default)
    AST_VISIT_POST_ORDER,    // Visit children before parent
    AST_VISIT_BOTH           // Visit before and after children
};

// ============================================================================
// Visitor Callback Types
// ============================================================================

// Forward declaration
struct ASTVisitor;

/** Nullable C++ callable wrapper for AST visitor callbacks.
 *
 * The public C-shaped visitor layout remains stable for the native ABI, while
 * the C++ implementation owns callback state through std::function. This
 * permits both plain function pointers and capturing lambdas without an
 * untyped callback table or a borrowed function/context pair.
 */
template <typename Signature>
class ASTCallback;

template <typename Result, typename... Args>
class ASTCallback<Result(Args...)> {
   public:
    using Function = Result (*)(Args...);

    constexpr ASTCallback() noexcept = default;
    constexpr ASTCallback(decltype(nullptr)) noexcept {}
    ASTCallback(Function function) : function_(function) {}

    template <typename Callable>
        requires(!std::is_same_v<std::remove_cvref_t<Callable>, ASTCallback> &&
                 std::is_invocable_r_v<Result, Callable&, Args...>)
    ASTCallback(Callable&& callable) : function_(std::forward<Callable>(callable)) {}

    ASTCallback& operator=(decltype(nullptr)) noexcept {
        function_ = nullptr;
        return *this;
    }

    ASTCallback& operator=(Function function) {
        function_ = function;
        return *this;
    }

    template <typename Callable>
        requires(!std::is_same_v<std::remove_cvref_t<Callable>, ASTCallback> &&
                 std::is_invocable_r_v<Result, Callable&, Args...>)
    ASTCallback& operator=(Callable&& callable) {
        function_ = std::forward<Callable>(callable);
        return *this;
    }

    Result operator()(Args... args) const {
        if constexpr (std::is_void_v<Result>) {
            if (function_) {
                function_(args...);
            }
        } else {
            return function_ ? function_(args...) : Result{};
        }
    }
    explicit constexpr operator bool() const noexcept {
        return function_ != nullptr;
    }

    friend constexpr bool operator==(ASTCallback callback,
                                    decltype(nullptr)) noexcept {
        return !callback;
    }
    friend constexpr bool operator!=(ASTCallback callback,
                                    decltype(nullptr)) noexcept {
        return static_cast<bool>(callback);
    }

   private:
    std::function<Result(Args...)> function_;
};

/**
 * @brief Expression visitor callback type
 * @param expr The expression node being visited
 * @param ctx User-provided context
 * @return Visitor result controlling traversal
 */
using ASTExprVisitorFn = ASTCallback<ASTVisitorResult(ASTExpr*, void*)>;

/**
 * @brief Statement visitor callback type
 * @param stmt The statement node being visited
 * @param ctx User-provided context
 * @return Visitor result controlling traversal
 */
using ASTStmtVisitorFn = ASTCallback<ASTVisitorResult(ASTStmt*, void*)>;

/**
 * @brief Declaration visitor callback type
 * @param decl The declaration node being visited
 * @param ctx User-provided context
 * @return Visitor result controlling traversal
 */
using ASTDeclVisitorFn = ASTCallback<ASTVisitorResult(ASTDecl*, void*)>;

using ASTTypeVisitorFn = ASTCallback<ASTVisitorResult(ASTTypeExpr*, void*)>;
using ASTPatternVisitorFn = ASTCallback<ASTVisitorResult(ASTPattern*, void*)>;

/**
 * @brief Program visitor callback type
 * @param program The program node being visited
 * @param ctx User-provided context
 * @return Visitor result controlling traversal
 */
using ASTProgramVisitorFn = ASTCallback<ASTVisitorResult(ASTProgram*, void*)>;

// ============================================================================
// Visitor Structure
// ============================================================================

/**
 * @brief AST Visitor structure with callbacks for each node type
 * 
 * Set callback pointers to NULL to skip visiting that node type.
 * The visitor will still traverse children even if the parent callback is NULL.
 */
struct ASTVisitor {
    // Traversal options
    ASTVisitorOrder order;           // Traversal order (default: pre-order)
    bool visit_implicit_nodes;       // Visit implicit/generated nodes
    
    // Program visitor
    ASTProgramVisitorFn visit_program;
    ASTProgramVisitorFn visit_program_post;  // For BOTH order

    ASTTypeVisitorFn visit_type;
    ASTTypeVisitorFn visit_type_post;
    ASTPatternVisitorFn visit_pattern;
    ASTPatternVisitorFn visit_pattern_post;
    
    // Expression visitors (by type)
    ASTExprVisitorFn visit_expr;             // Generic expression visitor
    ASTExprVisitorFn visit_expr_post;        // Post-order expression visitor
    ASTExprVisitorFn visit_integer;
    ASTExprVisitorFn visit_float;
    ASTExprVisitorFn visit_string;
    ASTExprVisitorFn visit_bool;
    ASTExprVisitorFn visit_null;
    ASTExprVisitorFn visit_identifier;
    ASTExprVisitorFn visit_binary;
    ASTExprVisitorFn visit_unary;
    ASTExprVisitorFn visit_ternary;
    ASTExprVisitorFn visit_grouping;
    ASTExprVisitorFn visit_call;
    ASTExprVisitorFn visit_index;
    ASTExprVisitorFn visit_member;
    ASTExprVisitorFn visit_array;
    ASTExprVisitorFn visit_assignment;
    
    // Statement visitors (by type)
    ASTStmtVisitorFn visit_stmt;             // Generic statement visitor
    ASTStmtVisitorFn visit_stmt_post;        // Post-order statement visitor
    ASTStmtVisitorFn visit_expr_stmt;
    ASTStmtVisitorFn visit_block;
    ASTStmtVisitorFn visit_if;
    ASTStmtVisitorFn visit_while;
    ASTStmtVisitorFn visit_for;
    ASTStmtVisitorFn visit_return;
    ASTStmtVisitorFn visit_break;
    ASTStmtVisitorFn visit_continue;
    ASTStmtVisitorFn visit_empty;
    
    // Declaration visitors (by type)
    ASTDeclVisitorFn visit_decl;             // Generic declaration visitor
    ASTDeclVisitorFn visit_decl_post;        // Post-order declaration visitor
    ASTDeclVisitorFn visit_var_decl;
    ASTDeclVisitorFn visit_func_decl;
    ASTDeclVisitorFn visit_struct_decl;
    
    // Error handling
    ASTCallback<void(const char*, Location, void*)> on_error;
    
    // User data
    void* user_data;
};

// ============================================================================
// Visitor Initialization
// ============================================================================

/**
 * @brief Initialize a visitor with default settings
 * @param visitor The visitor to initialize
 * 
 * All callbacks are set to NULL (no-op) and order is set to pre-order.
 */
void ast_visitor_init(ASTVisitor* visitor);

/**
 * @brief Reset a visitor to default state
 * @param visitor The visitor to reset
 */
void ast_visitor_reset(ASTVisitor* visitor);

// ============================================================================
// Visitor Traversal Functions
// ============================================================================

/**
 * @brief Visit an entire program
 * @param visitor The configured visitor
 * @param program The program to visit
 * @param ctx User context passed to callbacks
 * @return Final visitor result
 */
ASTVisitorResult ast_visitor_visit_program(
    const ASTVisitor* visitor,
    ASTProgram* program,
    void* ctx
);

/**
 * @brief Visit an expression node and its children
 * @param visitor The configured visitor
 * @param expr The expression to visit
 * @param ctx User context passed to callbacks
 * @return Final visitor result
 */
ASTVisitorResult ast_visitor_visit_expr(
    const ASTVisitor* visitor,
    ASTExpr* expr,
    void* ctx
);

ASTVisitorResult ast_visitor_visit_type(
    const ASTVisitor* visitor,
    ASTTypeExpr* type,
    void* ctx
);

ASTVisitorResult ast_visitor_visit_pattern(
    const ASTVisitor* visitor,
    ASTPattern* pattern,
    void* ctx
);

/**
 * @brief Visit a statement node and its children
 * @param visitor The configured visitor
 * @param stmt The statement to visit
 * @param ctx User context passed to callbacks
 * @return Final visitor result
 */
ASTVisitorResult ast_visitor_visit_stmt(
    const ASTVisitor* visitor,
    ASTStmt* stmt,
    void* ctx
);

/**
 * @brief Visit a declaration node and its children
 * @param visitor The configured visitor
 * @param decl The declaration to visit
 * @param ctx User context passed to callbacks
 * @return Final visitor result
 */
ASTVisitorResult ast_visitor_visit_decl(
    const ASTVisitor* visitor,
    ASTDecl* decl,
    void* ctx
);

// ============================================================================
// Convenience Visitor Creators
// ============================================================================

/**
 * @brief Create a simple expression counter visitor
 * @param visitor The visitor to configure
 * @param count_ptr Pointer to counter variable (will be incremented)
 */
void ast_visitor_make_counter(ASTVisitor* visitor, size_t* count_ptr);

/**
 * @brief Create a visitor that collects all identifiers
 * @param visitor The visitor to configure
 * @param names Array to store identifier names
 * @param max_names Maximum number of names to collect
 * @param count_ptr Pointer to count of collected names
 */
void ast_visitor_make_identifier_collector(
    ASTVisitor* visitor,
    const char** names,
    size_t max_names,
    size_t* count_ptr
);

// ============================================================================
// Visitor Context Helpers
// ============================================================================

/**
 * @brief Context for depth-tracking during traversal
 */
struct ASTVisitorDepthContext {
    size_t current_depth;
    size_t max_depth;
};

/**
 * @brief Context for collecting nodes
 */
struct ASTVisitorCollector {
    void** nodes;
    size_t count;
    size_t capacity;
};

/**
 * @brief Initialize a collector context
 * @param collector The collector to initialize
 * @param buffer Pre-allocated buffer for nodes
 * @param capacity Maximum number of nodes to collect
 */
void ast_visitor_collector_init(
    ASTVisitorCollector* collector,
    void** buffer,
    size_t capacity
);

/**
 * @brief Add a node to the collector
 * @param collector The collector
 * @param node The node to add
 * @return true if added, false if full
 */
bool ast_visitor_collector_add(ASTVisitorCollector* collector, void* node);

// ============================================================================
// Specialized Traversal Functions
// ============================================================================

/**
 * @brief Visit only expression nodes in a program (skips other nodes)
 * @param visitor The configured visitor
 * @param program The program to scan
 * @param ctx User context
 * @return Final visitor result
 */
ASTVisitorResult ast_visitor_visit_all_exprs(
    const ASTVisitor* visitor,
    ASTProgram* program,
    void* ctx
);

/**
 * @brief Visit nodes matching a predicate
 * @param visitor The configured visitor
 * @param program The program to scan
 * @param predicate Function returning true for nodes to visit
 * @param ctx User context
 * @return Final visitor result
 */
using ASTNodePredicate = ASTCallback<bool(void*, void*)>;

ASTVisitorResult ast_visitor_visit_matching(
    const ASTVisitor* visitor,
    ASTProgram* program,
    ASTNodePredicate predicate,
    void* predicate_ctx,
    void* visitor_ctx
);

// ============================================================================
// AST Walking Utilities
// ============================================================================

/**
 * @brief Count total nodes in a program
 * @param program The program to count
 * @return Total number of AST nodes
 */
size_t ast_count_nodes(const ASTProgram* program);

/**
 * @brief Count expression nodes in a program
 * @param program The program to count
 * @return Number of expression nodes
 */
size_t ast_count_exprs(const ASTProgram* program);

/**
 * @brief Count statement nodes in a program
 * @param program The program to count
 * @return Number of statement nodes
 */
size_t ast_count_stmts(const ASTProgram* program);

/**
 * @brief Count declaration nodes in a program
 * @param program The program to count
 * @return Number of declaration nodes
 */
size_t ast_count_decls(const ASTProgram* program);

/**
 * @brief Get maximum nesting depth of the AST
 * @param program The program to analyze
 * @return Maximum depth (1 = flat, 2 = one level of nesting, etc.)
 */
size_t ast_max_depth(const ASTProgram* program);

/**
 * @brief Check if an expression contains a specific identifier
 * @param expr The expression to search
 * @param name The identifier name to find
 * @return true if identifier is found
 */
bool ast_expr_contains_identifier(const ASTExpr* expr, const char* name);

/**
 * @brief Find all function calls in a program
 * @param program The program to search
 * @param calls Array to store call expressions
 * @param max_calls Maximum number to find
 * @return Number of calls found
 */
size_t ast_find_calls(
    const ASTProgram* program,
    ASTExpr** calls,
    size_t max_calls
);

/**
 * @brief Find all variable declarations in a program
 * @param program The program to search
 * @param decls Array to store declarations
 * @param max_decls Maximum number to find
 * @return Number of declarations found
 */
size_t ast_find_var_decls(
    const ASTProgram* program,
    ASTDecl** decls,
    size_t max_decls
);

#endif // VJ_AST_VISITOR_H
