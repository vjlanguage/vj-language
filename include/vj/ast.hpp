/**
 * @file ast.hpp
 * @brief Abstract Syntax Tree (AST) definitions for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * This header defines all AST node types used by the vjlanguage parser.
 * The AST represents the syntactic structure of a program as a tree.
 */

#ifndef VJ_AST_HPP
#define VJ_AST_HPP

#include "token.hpp"
#include "vj/arena.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "vj/lexer/token_type.hpp"
namespace vj::lexer {
// The complete definition is required by C++ consumers that name
// ASTTokenKind enumerators directly.
}
using ASTTokenKind = vj::lexer::TokenType;

// Forward declarations
struct ASTNode;
struct ASTExpr;
struct ASTStmt;
struct ASTDecl;
struct ASTTypeExpr;
struct ASTPattern;
struct ASTInterfaceDecl;
struct VJImportDecl;
struct VJExportDecl;

// ============================================================================
// Comment Trivia (for preserving comments through formatting)
// ============================================================================

/**
 * @brief Represents a single comment
 */
struct Comment {
    const char* text;       // Comment text (including // or /* */)
    size_t length;          // Length of comment text
    bool is_line_comment;   // true for //, false for /* */
    int line;               // Original line number in source (1-based)
};

/**
 * @brief Comment trivia attached to AST nodes
 * Leading comments appear before the node, trailing appear after (on same line)
 */
struct CommentTrivia {
    Comment* leading;       // Comments before the node
    size_t leading_count;
    Comment* trailing;      // Comments after the node (inline, same line)
    size_t trailing_count;
};

// ============================================================================
// Visibility Modifiers
// ============================================================================

/**
 * @brief Visibility levels for declarations
 * Controls which modules/scopes can access a declaration
 */
enum class Visibility : unsigned char {
    VISIBILITY_PRIVATE,     // Default: only visible within module
    VISIBILITY_PUBLIC,      // pub: visible to all modules
    VISIBILITY_CRATE,       // pub(crate): visible within entire crate
    VISIBILITY_SUPER,       // pub(super): visible to parent module
    VISIBILITY_MODULE,      // pub(in path): visible to specific module path
};

/**
 * @brief Visibility information for declarations
 */
struct VisibilityInfo {
    Visibility level;
    const char* module_path;    // For VISIBILITY_MODULE: the path
    size_t module_path_length;
};

// ============================================================================
// Type Expression (for generics support)
// ============================================================================

/**
 * @brief Type expression kinds
 */
enum class ASTTypeExprKind : unsigned char {
    AST_TYPE_PRIMITIVE,     // int, float, bool, string, void
    AST_TYPE_NAMED,         // User-defined type name
    AST_TYPE_GENERIC_PARAM, // Type parameter: T, U
    AST_TYPE_APPLIED,       // Generic type application: List<int>, Map<K, V>
    AST_TYPE_ARRAY,         // Array type: [int], [T]
    AST_TYPE_FUNCTION,      // Function type: (int, int) -> int
    AST_TYPE_NULLABLE,      // Nullable type: int?, T?
    AST_TYPE_UNION,         // Union type: int | string
    AST_TYPE_POINTER,       // Pointer type: *byte, *int
    AST_TYPE_REFERENCE,     // Reference type: &T
};

struct ASTTypeExpr;

struct ASTTypeNamedData {
    const char* name;
    size_t length;
};

struct ASTTypeAppliedData {
    ASTTypeExpr* base;
    ASTTypeExpr** type_args;
    size_t arg_count;
};

struct ASTTypeArrayData {
    ASTTypeExpr* element_type;
    int64_t size;
};

struct ASTTypeFunctionData {
    ASTTypeExpr** param_types;
    const char** param_names;
    size_t* param_name_lengths;
    size_t param_count;
    bool is_variadic;
    ASTTypeExpr* return_type;
};

struct ASTTypeNullableData {
    ASTTypeExpr* inner;
};

struct ASTTypeUnionData {
    ASTTypeExpr** members;
    size_t member_count;
};

struct ASTTypePointerData {
    ASTTypeExpr* pointee;
};

/**
 * @brief Type expression node for structured type annotations
 */
struct ASTTypeExpr {
    ASTTypeExprKind kind;
    Location location;

    union {
        // AST_TYPE_PRIMITIVE, AST_TYPE_NAMED, AST_TYPE_GENERIC_PARAM
        ASTTypeNamedData named;

        // AST_TYPE_APPLIED: e.g., List<int>, Map<string, T>
        ASTTypeAppliedData applied;

        // AST_TYPE_ARRAY: e.g., [int], [T]
        ASTTypeArrayData array;

        // AST_TYPE_FUNCTION: e.g., (int, int) -> int or (x: int, y: int) -> int
        ASTTypeFunctionData function;

        // AST_TYPE_NULLABLE: e.g., int?
        ASTTypeNullableData nullable;

        // AST_TYPE_UNION: e.g., int | string | null
        ASTTypeUnionData union_type;

        // AST_TYPE_POINTER: e.g., *byte, *int
        ASTTypePointerData pointer;
    } as;
};

/**
 * @brief Type parameter declaration for generics
 * Syntax: T, T: Constraint, T = DefaultType
 */
struct ASTTypeParam {
    const char* name;           // Parameter name (e.g., "T")
    size_t name_length;
    ASTTypeExpr* constraint;    // Optional constraint (e.g., T: Comparable) - deferred to traits
    ASTTypeExpr* default_type;  // Optional default (e.g., T = int)
};

enum class ASTGrammarPayloadKind : unsigned int {
    AST_GRAMMAR_INVALID = 0,
    AST_GRAMMAR_GENERIC_PARAMS = 0x475001,
    AST_GRAMMAR_GENERIC_ARGS = 0x475002,
    AST_GRAMMAR_INTERFACE_METHOD = 0x475003,
    AST_GRAMMAR_INTERFACE_FIELD = 0x475004,
    AST_GRAMMAR_ENUM_VARIANT = 0x475005,
    AST_GRAMMAR_PARAM = 0x475006,
    AST_GRAMMAR_PARAM_LIST = 0x475007,
};

struct ASTGenericParamList {
    ASTGrammarPayloadKind kind;
    ASTTypeParam* params;
    size_t count;
    Location location;
};

struct ASTGenericArgList {
    ASTGrammarPayloadKind kind;
    ASTTypeExpr** args;
    size_t count;
    Location location;
};

/**
 * @brief Function parameter (defined early for use in ASTLambdaExpr)
 */
struct ASTParam {
    const char* name;
    size_t name_length;
    const char* type_name;      // Optional type annotation (legacy string format)
    size_t type_name_length;
    ASTTypeExpr* type_expr;     // Structured type expression (for generics)
    bool is_variadic;           // true if this is a variadic parameter (...)
    struct ASTExpr* default_expr; // Optional default value expression (NULL if required)
    struct Symbol* checked_binding; // Borrowed body-checking identity; not cloned.
};

// Checking-session-owned formal storage. Source clones must be checked again.
// An alias names the same parameter slot, not a second argument or value copy.
struct ASTCheckedFormal {
    const struct Symbol* binding;
    const struct Type* type;
    const struct Symbol* alias;
};

struct ASTParamPayload {
    ASTGrammarPayloadKind kind;
    ASTParam param;
    Location location;
};

struct ASTParamListPayload {
    ASTGrammarPayloadKind kind;
    ASTParam* params;
    size_t count;
    bool is_variadic;
    Location location;
};

// ============================================================================
// AST Node Types
// ============================================================================

/**
 * @brief Expression node types
 */
enum class ASTExprType : unsigned char {
    // Literals
    EXPR_INTEGER,           // Integer literal: 42
    EXPR_FLOAT,             // Float literal: 3.14
    EXPR_STRING,            // String literal: "hello"
    EXPR_INTERPOLATED,      // Interpolated string: "Hello, ${name}!"
    EXPR_BOOL,              // Boolean literal: true, false
    EXPR_NULL,              // Null literal: null
    EXPR_IDENTIFIER,        // Variable reference: x, foo

    // Operators
    EXPR_BINARY,            // Binary operation: a + b
    EXPR_UNARY,             // Unary operation: -x, !flag
    EXPR_TERNARY,           // Ternary: cond ? a : b

    // Grouping
    EXPR_GROUPING,          // Parenthesized: (expr)

    // Access
    EXPR_CALL,              // Function call: foo(a, b)
    EXPR_INDEX,             // Array access: arr[i]
    EXPR_MEMBER,            // Member access: obj.field
    EXPR_SCOPE_ACCESS,      // Scope resolution: module::func, Type::Variant

    // Compound
    EXPR_ARRAY,             // Array literal: [1, 2, 3]
    EXPR_TUPLE,             // Tuple literal: (1, "x")
    EXPR_STRUCT,            // Struct literal: Point{ x: 1.0, y: 2.0 }
    EXPR_OBJECT,            // Object/map literal: { key: value }
    EXPR_ASSIGNMENT,        // Assignment: x = 42
    EXPR_DESTRUCT_ASSIGN,   // Destructuring assignment: [a, b] = arr
    EXPR_LAMBDA,            // Lambda/arrow function: (x, y) => x + y
    EXPR_COMPTIME,          // Compile-time block: comptime { ... }
    EXPR_MACRO_CALL,        // Macro call: @macro_name(args)
    EXPR_MATCH,             // Match expression: match expr { ... }
    EXPR_CAST,              // Type cast: value as Type
};

/**
 * @brief Statement node types
 */
enum class ASTStmtType : unsigned char {
    STMT_EXPRESSION,        // Expression statement
    STMT_BLOCK,             // Block: { ... }
    STMT_IF,                // If statement
    STMT_WHILE,             // While loop
    STMT_FOR,               // For loop (C-style)
    STMT_FOR_IN,            // For-in loop: for x in collection
    STMT_RETURN,            // Return statement
    STMT_THROW,             // Throw statement
    STMT_BREAK,             // Break statement
    STMT_CONTINUE,          // Continue statement
    STMT_DEFER,             // Defer statement
    STMT_EMPTY,             // Empty statement (;)
    STMT_COMPTIME,          // Compile-time statement: comptime { ... }
    STMT_DECL,              // Declaration statement (wraps a declaration in statement context)
    STMT_TRY,               // Try-catch-finally statement
};

/**
 * Workflow control carried by a structured workflow block.
 *
 * The control is part of the parsed VJ AST. It is not inferred from a
 * runtime helper call or from a C++ member name.
 */
enum class ASTWorkflowControlKind : unsigned char {
    AST_WORKFLOW_CONTROL_NONE = 0,
    AST_WORKFLOW_CONTROL_PARALLEL,
    AST_WORKFLOW_CONTROL_JOIN,
    AST_WORKFLOW_CONTROL_RETRY,
    AST_WORKFLOW_CONTROL_TIMEOUT,
    AST_WORKFLOW_CONTROL_WAIT,
    AST_WORKFLOW_CONTROL_CHOOSE,
    AST_WORKFLOW_CONTROL_RACE,
    AST_WORKFLOW_CONTROL_FOR_EACH,
    AST_WORKFLOW_CONTROL_MAP,
    AST_WORKFLOW_CONTROL_REDUCE,
    AST_WORKFLOW_CONTROL_COMPENSATE,
    AST_WORKFLOW_CONTROL_ONCE,
    AST_WORKFLOW_CONTROL_CANCEL,
    AST_WORKFLOW_CONTROL_DELAY,
    AST_WORKFLOW_CONTROL_TIMER,
    AST_WORKFLOW_CONTROL_AWAIT_EVENT,
};

enum class ASTWorkflowJoinMode : unsigned char {
    AST_WORKFLOW_JOIN_NONE = 0,
    AST_WORKFLOW_JOIN_ALL,
    AST_WORKFLOW_JOIN_ANY,
};

/**
 * @brief Declaration node types
 */
enum class ASTDeclType : unsigned char {
    DECL_VARIABLE,          // Variable declaration: let x = 42
    DECL_FUNCTION,          // Function declaration: func foo() {}
    DECL_STRUCT,            // Struct declaration
    DECL_ENUM,              // Enum declaration
    DECL_INTERFACE,         // Interface declaration
    DECL_IMPL,              // Impl block
    DECL_DESTRUCTURE,       // Destructuring declaration: let [a, b] = arr
    DECL_MACRO,             // Macro declaration: macro name(args) { ... }
    DECL_IMPORT,            // Import declaration: import { a } from "module"
    DECL_EXPORT,            // Export declaration: export func foo() {}
    DECL_MODULE,            // Module declaration: mod name { ... }
    DECL_TYPE_ALIAS,        // Type alias: type Name = Type
};

// ============================================================================
// Expression Nodes
// ============================================================================

/**
 * @brief Integer literal expression
 */
struct ASTIntegerLit {
    long long value;
    bool requires_unary_minus;
};

/**
 * @brief Float literal expression
 */
struct ASTFloatLit {
    double value;
};

/**
 * @brief String literal expression
 */
struct ASTStringLit {
    const char* value;
    size_t length;
};

struct ASTInterpStringData {
    const char* value;
    size_t length;
};

/**
 * @brief Part of an interpolated string
 * Can be either a string literal or an expression to embed
 */
struct ASTInterpPart {
    bool is_literal;        // true: string part, false: expression
    union {
        ASTInterpStringData string;
        ASTExpr* expr;      // Expression to interpolate
    } as;
};

/**
 * @brief Interpolated string expression
 * Syntax: "Hello, ${name}! You have ${count} messages."
 */
struct ASTInterpolatedStr {
    ASTInterpPart* parts;   // Array of string parts and expressions
    size_t part_count;
    bool is_template;
};

/**
 * @brief Boolean literal expression
 */
struct ASTBoolLit {
    bool value;
};

/**
 * @brief Identifier expression
 */
struct ASTIdentifier {
    const char* name;
    size_t length;
    // Borrowed from the checking session; clones must be checked again.
    const struct Symbol* checked_binding;
};

/**
 * @brief Binary operation expression
 */
struct ASTBinaryExpr {
    ASTExpr* left;
    ASTExpr* right;
    ASTTokenKind op;           // Operator token type
    // Borrowed overload facts, published by successful binary checking.
    const struct Symbol* checked_operator_target;
    const struct Type* checked_operator_signature;
};

/**
 * @brief Unary operation expression
 */
struct ASTUnaryExpr {
    ASTExpr* operand;
    ASTTokenKind op;           // Operator token type
    bool prefix;            // true for prefix (-x), false for postfix (x++)
};

/**
 * @brief Ternary (conditional) expression
 */
struct ASTTernaryExpr {
    ASTExpr* condition;
    ASTExpr* then_expr;
    ASTExpr* else_expr;
};

/**
 * @brief Grouping expression (parenthesized)
 */
struct ASTGroupingExpr {
    ASTExpr* expr;
};

/**
 * @brief Function call expression
 */
struct ASTCallExpr {
    ASTExpr* callee;        // Function being called
    ASTTypeExpr** type_args; // Explicit generic type arguments, if present
    size_t type_arg_count;
    ASTExpr** arguments;    // Array of argument expressions
    size_t arg_count;
    ASTExpr* workflow_with_expr; // Explicit workflow data input from a trailing `with Expr` clause.
    // Borrowed from the semantic type arena; valid for the checked program's
    // lifetime. Null until a call has passed argument validation.
    // This is a signature fact, not a selected declaration or dispatch target.
    struct Type* checked_signature;
    size_t checked_receiver_parameter_count;
    // Borrowed declaration identity, published only after successful checking.
    const struct Symbol* checked_target;
    // Receiver-first operands published by successful argument checking.
    // Ordinary calls borrow arguments directly; receiver calls own an arena list.
    ASTExpr* const* checked_arguments;
    size_t checked_argument_count;
    // Own generic arguments in declaration order; values may reference an
    // enclosing template's parameters until concrete instance collection.
    struct Type* const* checked_generic_arguments;
    size_t checked_generic_argument_count;
    // Canonical receiver-variable bindings, separate from method parameters.
    const struct TypeSubstitution* checked_receiver_substitution;
};

/**
 * @brief Array index expression
 */
struct ASTIndexExpr {
    ASTExpr* array;
    ASTExpr* index;
};

/**
 * @brief Member access expression
 */
enum class ASTMemberOperation : uint8_t { None, ArrayLength, ArrayAppend };

struct ASTMemberExpr {
    ASTMemberOperation checked_operation; // Published only by successful member checking.
    const struct Symbol* checked_binding; // Borrowed checked namespace member; clones clear it.
    ASTExpr* object;
    const char* member;
    size_t member_length;
};

/**
 * @brief Scope resolution expression (:: operator)
 * Used for: module::function, Type::Variant, Type::CONSTANT
 */
struct ASTScopeExpr {
    const struct Symbol* checked_binding; // Borrowed checked member; clones clear it.
    ASTExpr* object;         // The namespace/type being accessed
    const char* name;        // The name being accessed
    size_t name_length;
};

/**
 * @brief Array literal expression
 */
struct ASTArrayLit {
    ASTExpr** elements;
    size_t count;
    /** Parallel to elements; nullptr means no spread elements. */
    bool* is_spread;
};

/**
 * @brief Struct field in struct literal
 */
struct ASTStructField {
    const char* name;
    size_t name_length;
    ASTExpr* value;
    /** When true, value is the spread source; name/name_length unused. */
    bool is_spread;
    /** Preserve whether an object key was written as a quoted string. */
    bool key_is_string;
};

/**
 * @brief Struct literal expression
 * Syntax: TypeName{ field: value, field2: value2 }
 */
struct ASTStructLit {
    const char* type_name;
    size_t type_name_length;
    ASTStructField* fields;
    size_t field_count;
};

/**
 * @brief Untyped object/map literal expression
 * Syntax: { key: value, "other-key": value }
 */
struct ASTObjectLit {
    ASTStructField* fields;
    size_t field_count;
};

/**
 * @brief Assignment expression
 */
// Borrowed checking-session evidence. Cloning clears this chain and rechecking
// replaces it; source and target types retain their canonical session owners.
enum class ASTCheckedConversionKind : unsigned char { Contextual, FlowNarrowing };
struct ASTCheckedConversion {
    ASTCheckedConversionKind kind;
    const struct Type* source_type;
    const struct Type* target_type;
    const struct Symbol* storage_binding;
    const ASTCheckedConversion* previous;
};

struct ASTAssignExpr {
    const ASTCheckedConversion* checked_storage_conversion;
    ASTExpr* target;
    ASTExpr* value;
    ASTTokenKind op;           // Assignment operator (=, +=, -=, etc.)
};

/**
 * @brief Destructuring assignment expression
 * Syntax: [a, b] = arr  or  {x, y} = obj
 */
struct ASTDestructAssignExpr {
    ASTPattern* pattern;          // The canonical assignment pattern
    ASTExpr* value;               // The value being destructured
};

/**
 * @brief Captured variable information for closures
 */
struct ASTCapture {
    const struct Symbol* checked_binding; // Borrowed checking-session identity; cleared by cloning.
    const char* name;       // Variable name
    size_t name_length;     // Name length
    bool is_mutable;        // Whether the capture is mutable
    bool is_local;          // true if from immediate parent, false if from outer scope
    uint32_t scope_depth;   // Depth of the scope where variable is defined
    uint32_t index;         // Index in the capture array
};

/**
 * @brief Lambda/arrow function expression
 * Syntax: (x, y) => x + y  or  (x, y) => { return x + y }
 */
struct ASTLambdaExpr {
    ASTParam* params;
    size_t param_count;
    ASTExpr* body_expr;     // For expression body: (x) => x + 1
    ASTStmt* body_block;    // For block body: (x) => { return x + 1 }
    bool is_expression;     // true if body_expr, false if body_block
    bool is_async;          // true if declared `async (params) => ...`

    // Borrowed lexical scope from the checking session; clones must be checked again.
    struct Scope* checked_scope;

    // Capture analysis results (filled in by semantic analyzer)
    ASTCapture* captures;   // Array of captured variables
    size_t capture_count;   // Number of captured variables

    // Type inference results (filled in by type checker)
    struct Type* inferred_type;  // Inferred function type
    const ASTCheckedFormal* checked_formals;
    size_t checked_formal_count;
    bool checked_formals_published;
};

/**
 * @brief Compile-time expression
 * Syntax: comptime expr  or  comptime { ... }
 */
struct ASTComptimeExpr {
    ASTExpr* expr;          // For comptime expr
    ASTExpr* materialized;  // Evaluated expression used by checked lowering
    ASTStmt* block;         // For comptime { ... }
    bool is_block;          // true if block, false if expr
};

/**
 * @brief Macro call expression
 * Syntax: @macro_name(args)
 */
struct ASTMacroCallExpr {
    const char* name;
    size_t name_length;
    ASTExpr** args;
    size_t arg_count;
};

// ============================================================================
// Pattern Matching
// ============================================================================

/**
 * @brief Pattern kind for match expressions
 */
enum class ASTPatternKind : unsigned char {
    PATTERN_WILDCARD,       // _ - matches anything
    PATTERN_LITERAL,        // 42, "hello", true
    PATTERN_IDENTIFIER,     // x - binds value to identifier
    PATTERN_ARRAY,          // [a, b, c] or [head, ...rest]
    PATTERN_TUPLE,          // (a, b, c) pattern; uses tuple sequence storage
    PATTERN_STRUCT,         // Point{ x, y } or { x: px, y: py }
    PATTERN_VARIANT,        // Some(value), None
    PATTERN_RANGE,          // 1..10 or 'a'..'z'
    PATTERN_OR,             // pattern1 | pattern2
    PATTERN_GUARD,          // pattern if condition
};

enum class ASTPatternContext : unsigned char {
    PATTERN_CONTEXT_MATCH,
    PATTERN_CONTEXT_DECLARATION,
    PATTERN_CONTEXT_ASSIGNMENT,
    PATTERN_CONTEXT_ITERATION,
    PATTERN_CONTEXT_CATCH,
};

struct ASTPattern;
struct ASTPatternField;

struct ASTPatternLiteralData {
    ASTExpr* value;
};

struct ASTPatternIdentifierData {
    const char* name;
    size_t name_length;
    bool is_mutable;
};

struct ASTPatternArrayData {
    struct ASTPattern** elements;
    size_t element_count;
    struct ASTPattern* rest;
};

struct ASTPatternStructData {
    const char* type_name;
    size_t type_name_length;
    struct ASTPatternField* fields;
    size_t field_count;
    struct ASTPattern* rest;
};

struct ASTPatternVariantData {
    const char* name;
    size_t name_length;
    struct ASTPattern* inner;
    bool is_type_pattern;
};

struct ASTPatternRangeData {
    ASTExpr* start;
    ASTExpr* end;
    bool inclusive;
};

struct ASTPatternOrData {
    struct ASTPattern** patterns;
    size_t pattern_count;
};

struct ASTPatternGuardData {
    struct ASTPattern* pattern;
    ASTExpr* condition;
};

/**
 * @brief Pattern node for match expressions
 */
struct ASTPattern {
    // Borrowed checking-session identities; cloning clears these fields.
    const struct Type* checked_type = nullptr;
    const struct Symbol* checked_binding = nullptr;
    const struct Symbol* checked_variant = nullptr;
    ASTPatternKind kind;
    Location location;

    union {
        // PATTERN_LITERAL
        ASTPatternLiteralData literal;

        // PATTERN_IDENTIFIER
        ASTPatternIdentifierData identifier;

        // PATTERN_ARRAY
        ASTPatternArrayData array;

        // PATTERN_STRUCT
        ASTPatternStructData struct_pattern;

        // PATTERN_VARIANT
        ASTPatternVariantData variant;

        // PATTERN_RANGE
        ASTPatternRangeData range;

        // PATTERN_OR
        ASTPatternOrData or_pattern;

        // PATTERN_GUARD
        ASTPatternGuardData guard;
    } as;
};

/**
 * @brief Field in a struct pattern
 */
struct ASTPatternField {
    const char* name;               // Field name
    size_t name_length;
    ASTPattern* pattern;            // Pattern for field value (NULL for shorthand)
};

/**
 * @brief Match arm (case in match expression)
 * Syntax: pattern => expr  or  pattern => { stmts }
 */
struct ASTMatchArm {
    ASTPattern* pattern;            // The pattern to match
    ASTExpr* value;                 // Result expression (for expr form)
    ASTStmt* body;                  // Body block (for block form)
    bool is_block;                  // true if body, false if value
    Location location;              // Pattern start (for comment attachment)
    CommentTrivia comments;         // Leading / trailing arm comments
};

/**
 * @brief Match expression
 * Syntax: match expr { arm1, arm2, ... }
 */
struct ASTMatchExpr {
    ASTExpr* subject;               // Expression being matched
    ASTMatchArm* arms;              // Array of match arms
    size_t arm_count;
    /** Exclusive end at the closing `}` when the parser retains it. */
    Location end_location;
};

/**
 * @brief Type cast expression
 * Syntax: value as Type
 */
struct ASTCastExpr {
    ASTExpr* operand;
    ASTTypeExpr* target_type;
};

/**
 * @brief Expression node
 */
struct ASTExpr {
    const ASTCheckedConversion* checked_conversion;
    ASTExprType type;
    Location location;
    struct Type* inferred_type;  // Filled by semantic analysis for downstream lowering.
    bool is_workflow_activity;   // Semantic resolution marked this expression as an Activity.

    union {
        ASTIntegerLit integer_lit;
        ASTFloatLit float_lit;
        ASTStringLit string_lit;
        ASTInterpolatedStr interpolated;
        ASTBoolLit bool_lit;
        bool null_literal_is_undefined;
        ASTIdentifier identifier;
        ASTBinaryExpr binary;
        ASTUnaryExpr unary;
        ASTTernaryExpr ternary;
        ASTGroupingExpr grouping;
        ASTCallExpr call;
        ASTIndexExpr index;
        ASTMemberExpr member;
        ASTScopeExpr scope;
        ASTArrayLit array;
        ASTStructLit struct_lit;
        ASTObjectLit object_lit;
        ASTAssignExpr assign;
        ASTDestructAssignExpr destruct_assign;
        ASTLambdaExpr lambda;
        ASTComptimeExpr comptime;
        ASTMacroCallExpr macro_call;
        ASTMatchExpr match;
        ASTCastExpr cast;
    } as;
};

// ============================================================================
// Statement Nodes
// ============================================================================

/**
 * @brief Expression statement
 */
struct ASTExprStmt {
    ASTExpr* expr;
};

struct ASTWorkflowChoiceArm {
    ASTExpr* condition; // NULL for the required terminal else arm
    ASTStmt* body;
    bool is_else;
};

/**
 * @brief Block statement
 */
struct ASTBlockStmt {
    ASTStmt** statements;
    size_t count;
    ASTWorkflowControlKind workflow_control;
    ASTWorkflowJoinMode workflow_join_mode;
    uint64_t workflow_retry_max_attempts;
    uint64_t workflow_retry_backoff_ms;
    uint32_t workflow_retry_backoff_kind;
    ASTExpr* workflow_retry_predicate;
    ASTExpr* workflow_idempotency_key;
    uint64_t workflow_timeout_ms;
    uint64_t workflow_duration_ms;
    ASTExpr* workflow_event_selector;
    ASTStmt* workflow_timeout_handler;
    ASTStmt* workflow_compensation_handler;
    ASTWorkflowChoiceArm* workflow_choice_arms;
    size_t workflow_choice_arm_count;
    const char* workflow_item_name;
    size_t workflow_item_name_length;
    ASTExpr* workflow_collection;
    uint64_t workflow_max_concurrency;
    bool workflow_parallel_for;
    const char* workflow_result_name;
    size_t workflow_result_name_length;
    const char* workflow_reducer_name;
    size_t workflow_reducer_name_length;
    size_t end_line;             // Line number of closing '}' (for comment attachment)
    Comment* inner_comments;     // Comments inside block after last statement (before '}')
    size_t inner_comment_count;
};

/**
 * @brief If statement
 */
struct ASTIfStmt {
    ASTExpr* condition;
    ASTStmt* then_branch;
    ASTStmt* else_branch;   // NULL if no else
    // If-let binding: if (let x = expr) { ... }
    const char* binding_name;       // NULL if not an if-let
    size_t binding_name_length;
    ASTExpr* binding_value;         // The expression being unwrapped
    struct Symbol* checked_binding; // Borrowed then-branch binding identity; cleared by cloning.
};

/**
 * @brief While loop statement
 */
struct ASTWhileStmt {
    ASTExpr* condition;
    ASTStmt* body;
};

/**
 * @brief For loop statement (C-style)
 */
struct ASTForStmt {
    ASTStmt* init;          // Initializer (declaration or expression)
    ASTExpr* condition;     // Loop condition
    ASTExpr* increment;     // Increment expression
    ASTStmt* body;
};

/**
 * @brief For-in loop statement
 * Syntax: for x in collection { ... }
 * Or:     for i in 0..10 { ... }
 * Or:     for (key, value) in map { ... }
 */
struct ASTForInStmt {
    ASTPattern* pattern;    // Canonical iteration binding pattern

    ASTExpr* iterable;      // The collection/range to iterate over
    ASTExpr* range_end;     // For ranges: end value (NULL for collections)
    bool range_inclusive;   // For ranges: true if ..= (inclusive)
    ASTStmt* body;
};

/**
 * @brief Return statement
 */
struct ASTReturnStmt {
    ASTExpr* value;         // NULL for bare return
    // Workflow output reuses the scalar expression payload while retaining
    // source-level output ownership in the shared AST contract.
    bool is_workflow_output;
    const char* workflow_output_name;
    size_t workflow_output_name_length;
    bool is_workflow_publish;
    const char* workflow_publish_name;
    size_t workflow_publish_name_length;
    bool is_workflow_artifact;
    const char* workflow_artifact_name;
    size_t workflow_artifact_name_length;
};

/**
 * @brief Throw statement
 * Syntax: throw expression
 */
struct ASTThrowStmt {
    ASTExpr* value;         // Expression to throw (required)
};

/**
 * @brief Defer statement
 * Syntax: defer expression; or defer { ... }
 * Executes the statement/block when the current scope exits.
 */
struct ASTDeferStmt {
    ASTStmt* stmt;          // Statement or block to execute on scope exit
};

/**
 * @brief Compile-time statement
 * Syntax: comptime { ... }
 */
struct ASTComptimeStmt {
    ASTStmt* body;          // Block statement to execute at compile time
};

/**
 * @brief Declaration statement (wraps a declaration in statement context)
 * Used for local variable declarations inside blocks
 */
struct ASTDeclStmt {
    struct ASTDecl* decl;   // The wrapped declaration
};

/**
 * @brief Catch clause in a try-catch statement
 * Syntax: catch (e) { ... } or catch (e: ErrorType) { ... }
 */
struct ASTCatchClause {
    const char* var_name;       // Exception variable name (e.g., "e")
    size_t var_name_length;
    const char* type_name;      // Optional exception type (e.g., "ErrorType"), NULL if untyped
    size_t type_name_length;
    ASTTypeExpr* type_expr;     // Structured exception type, including generic arguments
    ASTStmt* body;              // Catch block body
};

/**
 * @brief Try-catch-finally statement
 * Syntax: try { ... } catch (e) { ... } finally { ... }
 */
struct ASTTryCatchStmt {
    ASTStmt* try_body;          // The try block
    ASTCatchClause* catch_clauses;  // Array of catch clauses
    size_t catch_count;         // Number of catch clauses
    ASTStmt* finally_body;      // Finally block (NULL if no finally)
};

/**
 * @brief Statement node
 */
struct ASTStmt {
    ASTStmtType type;
    Location location;
    /** Exclusive end location when the parser has a complete statement span. */
    Location end_location;
    CommentTrivia comments;  // Leading and trailing comments

    union {
        ASTExprStmt expression;
        ASTBlockStmt block;
        ASTIfStmt if_stmt;
        ASTWhileStmt while_stmt;
        ASTForStmt for_stmt;
        ASTForInStmt for_in;
        ASTReturnStmt return_stmt;
        ASTThrowStmt throw_stmt;
        ASTDeferStmt defer_stmt;
        ASTComptimeStmt comptime;
        ASTDeclStmt decl_stmt;
        ASTTryCatchStmt try_catch;
    } as;
};

// ============================================================================
// Declaration Nodes
// ============================================================================

/**
 * @brief Variable declaration
 */
enum class ASTBindingKind : unsigned char {
    AST_BINDING_LET,
    AST_BINDING_MUT,
    AST_BINDING_CONST,
};

struct ASTVarDecl {
    const char* name;
    size_t name_length;
    ASTExpr* initializer;       // NULL if no initializer
    bool is_mutable;            // let vs mut
    ASTBindingKind binding_kind;
    const char* type_name;      // Optional type annotation (simple name)
    size_t type_name_length;
    struct ASTTypeExpr* type_expr;  // Optional structured type (for generics like Option<T>)
    bool is_workflow_input;      // `input name: Type` workflow binding, not a mutable local.
    struct Symbol* checked_binding; // Borrowed declaration identity; not cloned.
};

/**
 * @brief Function declaration
 * Supports generics: func foo<T, U>(a: T, b: U) -> T { ... }
 */
struct ASTFuncDecl {
    const char* name;
    size_t name_length;

    // Type parameters for generics: <T, U>
    ASTTypeParam* type_params;
    size_t type_param_count;

    ASTParam* params;
    size_t param_count;
    ASTStmt* body;              // Should be a block statement
    const char* return_type;    // Optional return type (legacy string format)
    size_t return_type_length;
    ASTTypeExpr* return_type_expr;  // Structured return type (for generics)
    bool is_variadic;           // true if function has variadic parameter
    bool is_operator;           // true if this is an operator overload
    bool is_exported;           // true if function is exported (export func ...)
    bool is_async;              // true if declared `async func` / `async fn`
    bool was_async;              // preserves async provenance after Promise lowering
    bool is_async_wrapper;       // lowered Promise wrapper; does not suspend itself
    ASTTypeExpr* async_result_type_expr; // source result type preserved by Promise lowering
    bool is_activity;            // true for a host-bound `activity` declaration
    const char* activity_effect; // optional effect name from `effect Name`
    size_t activity_effect_length;
    ASTTokenKind operator_token;  // The operator being overloaded (e.g., TOKEN_PLUS)
    const char* original_keyword; // Store original keyword ("func" or "fn")
    size_t original_keyword_length;
    bool semantic_body_checked;    // Body semantic state is complete for lazy promotion
    const ASTCheckedFormal* checked_formals;
    size_t checked_formal_count;
    bool checked_formals_published;
};

/**
 * @brief Struct field declaration
 */
struct ASTStructFieldDecl {
    const char* name;
    size_t name_length;
    const char* type_name;      // Type annotation (legacy string format)
    size_t type_name_length;
    ASTTypeExpr* type_expr;     // Structured type expression (for generics)
    ASTExpr* default_value;     // Optional default value
    bool is_public;             // Visibility: true if declared with 'pub'
    bool is_readonly;           // true if declared with 'readonly'
    Location location;          // Field name location (for comment attachment)
    CommentTrivia comments;     // Leading / trailing field comments
};

/**
 * @brief Property accessor declaration (get/set)
 * Syntax:
 *   get name -> Type { body }
 *   set name(param: Type) { body }
 */
struct ASTPropertyAccessor {
    const char* name;           // Property name
    size_t name_length;
    bool is_getter;             // true for get, false for set
    ASTParam* param;            // For setter: the parameter (NULL for getter)
    ASTTypeExpr* return_type;   // For getter: the return type (NULL for setter)
    ASTStmt* body;              // The accessor body (block statement)
};

/**
 * @brief Struct declaration
 * Supports generics: struct Box<T> { value: T; }
 */
struct ASTStructDecl {
    const char* name;
    size_t name_length;

    // Type parameters for generics: <T, U>
    ASTTypeParam* type_params;
    size_t type_param_count;

    // Fields
    ASTStructFieldDecl* fields;
    size_t field_count;

    // Methods (functions declared inside struct)
    struct ASTDecl** methods;
    size_t method_count;

    // Property accessors (get/set)
    ASTPropertyAccessor* accessors;
    size_t accessor_count;

    // Closing `}` line (1-based); comments before it attach as inner_comments
    size_t body_end_line;
    Comment* inner_comments;
    size_t inner_comment_count;
};

/**
 * @brief Destructuring declaration
 * Syntax: let [a, b] = arr  or  let {x, y} = point
 */
struct ASTDestructDecl {
    ASTPattern* pattern;
    ASTExpr* initializer;
    bool is_mutable;            // let vs mut
    ASTBindingKind binding_kind;
};

/**
 * @brief Macro declaration
 * Syntax: macro name(params...) { body }
 */
struct ASTMacroDecl {
    const char* name;
    size_t name_length;
    ASTParam* params;
    size_t param_count;
    ASTStmt* body;              // Macro body (block statement)
};

/**
 * @brief Enum variant
 * Syntax: Red, Green, Blue(int, int, int), Circle { radius: float }
 */
struct ASTEnumVariant {
    const char* name;
    size_t name_length;

    // Variant data (tuple-style or struct-style)
    bool has_data;
    bool is_struct_variant;      // true for { field: type }, false for (type, type)

    // For tuple variants: Color(int, int, int)
    ASTTypeExpr** tuple_types;
    size_t tuple_type_count;

    // For struct variants: Circle { radius: float }
    ASTStructFieldDecl* fields;
    size_t field_count;

    Location location;           // Variant name location (for comment attachment)
    CommentTrivia comments;      // Leading / trailing variant comments
};

struct ASTEnumVariantPayload {
    ASTGrammarPayloadKind kind;
    ASTEnumVariant variant;
    Location location;
};

/**
 * @brief Enum declaration
 * Syntax: enum Color { Red, Green, Blue }
 *         enum Option<T> { Some(T), None }
 */
struct ASTEnumDecl {
    const char* name;
    size_t name_length;

    // Type parameters for generics: <T, E>
    ASTTypeParam* type_params;
    size_t type_param_count;

    // Variants
    ASTEnumVariant* variants;
    size_t variant_count;
};

/**
 * @brief Impl block
 * Syntax: impl Shape { ... } or impl<T> Option<T> { ... }
 *         impl Interface for Shape { ... }
 */
struct ASTImplDecl {
    const char* type_name;
    size_t type_name_length;

    // Type parameters: impl<T> Option<T>
    ASTTypeParam* type_params;
    size_t type_param_count;

    // Type being implemented (can include generics)
    ASTTypeExpr* target_type;

    // Interface being implemented (optional): impl Interface for Type { ... }
    const char* interface_name;
    size_t interface_name_length;
    ASTTypeExpr* interface_type;  // Full interface type expression (for generics)

    // Methods
    struct ASTDecl** methods;
    size_t method_count;
};

/**
 * @brief Interface method signature (no body)
 * Syntax: func method_name(params...) -> ReturnType;
 */
struct ASTInterfaceMethod {
    const char* name;
    size_t name_length;
    ASTParam* params;
    size_t param_count;
    ASTTypeExpr* return_type;   // Return type (NULL for void)
    bool is_static;             // static methods
    Location location;          // Method name location (for comment attachment)
    CommentTrivia comments;     // Leading / trailing method comments
};

/**
 * @brief Interface field signature
 * Syntax: field_name: Type;
 */
struct ASTInterfaceField {
    const char* name;
    size_t name_length;
    ASTTypeExpr* type;          // Field type
    bool is_readonly;           // readonly fields
    Location location;          // Field name location (for comment attachment)
    CommentTrivia comments;     // Leading / trailing field comments
};

struct ASTInterfaceItem {
    ASTGrammarPayloadKind kind;
    Location location;
    union {
        ASTInterfaceMethod method;
        ASTInterfaceField field;
    } as;
};

/**
 * @brief Interface declaration
 * Syntax: interface Name<T> : Base1, Base2 { ... }
 */
struct ASTInterfaceDecl {
    const char* name;
    size_t name_length;

    // Type parameters for generic interfaces: interface List<T> { ... }
    ASTTypeParam* type_params;
    size_t type_param_count;

    // Interface inheritance: interface Foo : Bar, Baz { ... }
    ASTTypeExpr** base_interfaces;
    size_t base_count;

    // Method signatures (no bodies)
    ASTInterfaceMethod* methods;
    size_t method_count;

    // Field signatures
    ASTInterfaceField* fields;
    size_t field_count;
};

/**
 * @brief Type alias declaration
 * Syntax: type Name = Type
 *         type Result<T, E> = T | E
 */
struct ASTTypeAliasDecl {
    const char* name;
    size_t name_length;

    // Type parameters for generic aliases: type Result<T, E> = ...
    ASTTypeParam* type_params;
    size_t type_param_count;

    // The aliased type expression
    ASTTypeExpr* aliased_type;
};

/**
 * @brief Module declaration
 * Syntax: mod name { declarations... }
 */
struct ASTModuleDecl {
    const char* name;
    size_t name_length;

    // Declarations within the module
    struct ASTDecl** declarations;
    size_t decl_count;
};

/**
 * @brief Declaration node
 */
struct ASTDecl {
    ASTDeclType type;
    Location location;
    /** Exclusive end location of the complete declaration when the parser retains it. */
    Location end_location;
    CommentTrivia comments;  // Leading and trailing comments

    // Visibility modifier (pub, pub(crate), etc.)
    VisibilityInfo visibility;

    union {
        ASTVarDecl var;
        ASTFuncDecl func;
        ASTStructDecl struct_decl;
        ASTEnumDecl enum_decl;
        ASTInterfaceDecl interface_decl;
        ASTImplDecl impl;
        ASTDestructDecl destruct;
        ASTMacroDecl macro;
        VJImportDecl* import;
        VJExportDecl* export_decl;
        ASTModuleDecl module;
        ASTTypeAliasDecl type_alias;
    } as;
};

// ============================================================================
// Program (Top-Level)
// ============================================================================

/**
 * @brief Top-level program node
 *
 * Contains all declarations and statements in a source file
 */
struct ASTProgram {
    /** File-level documentation comments use the bang line or bang block form. */
    CommentTrivia module_comments;
    ASTDecl** declarations;
    ASTStmt** statements;
    VJImportDecl** imports;      // Import declarations
    VJExportDecl** exports;      // Export declarations
    size_t decl_count;
    size_t stmt_count;
    size_t import_count;
    size_t export_count;
};

// ============================================================================
// AST Creation Functions
// ============================================================================

// Expression constructors
ASTExpr* ast_integer_lit(Arena* arena, long long value, Location loc);
ASTExpr* ast_float_lit(Arena* arena, double value, Location loc);
ASTExpr* ast_string_lit(Arena* arena, const char* value, size_t length, Location loc);
ASTExpr* ast_interpolated_str(Arena* arena, ASTInterpPart* parts, size_t part_count, Location loc);
ASTExpr* ast_bool_lit(Arena* arena, bool value, Location loc);
ASTExpr* ast_null_lit(Arena* arena, Location loc);
ASTExpr* ast_identifier(Arena* arena, const char* name, size_t length, Location loc);
ASTExpr* ast_binary_expr(Arena* arena, ASTExpr* left, VJTokenType op, ASTExpr* right, Location loc);
ASTExpr* ast_unary_expr(Arena* arena, VJTokenType op, ASTExpr* operand, bool prefix, Location loc);
ASTExpr* ast_ternary_expr(Arena* arena, ASTExpr* cond, ASTExpr* then_e, ASTExpr* else_e, Location loc);
ASTExpr* ast_grouping_expr(Arena* arena, ASTExpr* inner, Location loc);
ASTExpr* ast_call_expr(Arena* arena, ASTExpr* callee, ASTExpr** args, size_t arg_count, Location loc);
ASTExpr* ast_call_expr_with_type_args(Arena* arena, ASTExpr* callee, ASTTypeExpr** type_args,
                                      size_t type_arg_count, ASTExpr** args, size_t arg_count,
                                      Location loc);
ASTExpr* ast_index_expr(Arena* arena, ASTExpr* array, ASTExpr* index, Location loc);
ASTExpr* ast_member_expr(Arena* arena, ASTExpr* object, const char* member, size_t len, Location loc);
ASTExpr* ast_scope_expr(Arena* arena, ASTExpr* object, const char* name, size_t len, Location loc);
ASTExpr* ast_array_lit(Arena* arena, ASTExpr** elements, size_t count, Location loc);
ASTExpr* ast_tuple_lit(Arena* arena, ASTExpr** elements, size_t count, Location loc);
ASTExpr* ast_struct_lit(Arena* arena, const char* type_name, size_t type_name_length,
                        ASTStructField* fields, size_t field_count, Location loc);
ASTExpr* ast_object_lit(Arena* arena, ASTStructField* fields, size_t field_count, Location loc);
ASTExpr* ast_assign_expr(Arena* arena, ASTExpr* target, VJTokenType op, ASTExpr* value, Location loc);
ASTExpr* ast_binary_expr(Arena* arena, ASTExpr* left, ASTTokenKind op, ASTExpr* right, Location loc);
ASTExpr* ast_unary_expr(Arena* arena, ASTTokenKind op, ASTExpr* operand, bool prefix, Location loc);
ASTExpr* ast_assign_expr(Arena* arena, ASTExpr* target, ASTTokenKind op, ASTExpr* value, Location loc);
ASTExpr* ast_destruct_assign_expr(Arena* arena, ASTPattern* pattern, ASTExpr* value, Location loc);
ASTExpr* ast_lambda_expr(Arena* arena, ASTParam* params, size_t param_count,
                         ASTExpr* body_expr, ASTStmt* body_block, Location loc);
ASTExpr* ast_comptime_expr(Arena* arena, ASTExpr* expr, ASTStmt* block, bool is_block, Location loc);
ASTExpr* ast_macro_call_expr(Arena* arena, const char* name, size_t len,
                             ASTExpr** args, size_t arg_count, Location loc);
ASTExpr* ast_match_expr(Arena* arena, ASTExpr* subject, ASTMatchArm* arms, size_t arm_count, Location loc);
ASTExpr* ast_cast_expr(Arena* arena, ASTExpr* operand, ASTTypeExpr* target_type, Location loc);

// Pattern constructors
ASTPattern* ast_pattern_wildcard(Arena* arena, Location loc);
ASTPattern* ast_pattern_literal(Arena* arena, ASTExpr* value, Location loc);
ASTPattern* ast_pattern_identifier(Arena* arena, const char* name, size_t len, bool is_mutable, Location loc);
ASTPattern* ast_pattern_array(Arena* arena, ASTPattern** elements, size_t count, ASTPattern* rest, Location loc);
ASTPattern* ast_pattern_tuple(Arena* arena, ASTPattern** elements, size_t count, Location loc);
ASTPattern* ast_pattern_struct(Arena* arena, const char* type_name, size_t type_len,
                                ASTPatternField* fields, size_t field_count, ASTPattern* rest,
                                Location loc);
ASTPattern* ast_pattern_variant(Arena* arena, const char* name, size_t len, ASTPattern* inner, Location loc);
ASTPattern* ast_pattern_type(Arena* arena, const char* name, size_t len, ASTPattern* inner, Location loc);
ASTPattern* ast_pattern_range(Arena* arena, ASTExpr* start, ASTExpr* end, bool inclusive, Location loc);
ASTPattern* ast_pattern_or(Arena* arena, ASTPattern** patterns, size_t count, Location loc);
ASTPattern* ast_pattern_guard(Arena* arena, ASTPattern* inner, ASTExpr* condition, Location loc);
bool ast_pattern_allowed_in_context(const ASTPattern* pattern, ASTPatternContext context,
                                    const ASTPattern** invalid_pattern);
bool ast_pattern_has_duplicate_bindings(const ASTPattern* pattern,
                                        const ASTPattern** duplicate_pattern);

// Match arm constructor
ASTMatchArm* ast_match_arm(Arena* arena, ASTPattern* pattern, ASTExpr* value, ASTStmt* body, bool is_block);

// Statement constructors
ASTStmt* ast_expr_stmt(Arena* arena, ASTExpr* expr, Location loc);
ASTStmt* ast_block_stmt(Arena* arena, ASTStmt** stmts, size_t count, Location loc);
ASTStmt* ast_workflow_control_stmt(Arena* arena, ASTWorkflowControlKind kind,
                                   ASTStmt* body, Location loc);
ASTStmt* ast_workflow_join_stmt(Arena* arena, ASTWorkflowJoinMode mode,
                                ASTStmt* body, Location loc);
ASTStmt* ast_workflow_retry_stmt(Arena* arena, uint64_t max_attempts,
                                 ASTStmt* body, Location loc);
ASTStmt* ast_workflow_timeout_stmt(Arena* arena, uint64_t timeout_ms, ASTStmt* body,
                                   ASTStmt* handler, Location loc);
ASTStmt* ast_workflow_compensate_stmt(Arena* arena, ASTStmt* body, Location loc);
ASTStmt* ast_workflow_wait_stmt(Arena* arena, ASTExpr* target, Location loc);
ASTStmt* ast_workflow_delay_stmt(Arena* arena, uint64_t duration_ms, Location loc);
ASTStmt* ast_workflow_timer_stmt(Arena* arena, uint64_t duration_ms, Location loc);
ASTStmt* ast_workflow_await_event_stmt(Arena* arena, ASTExpr* selector,
                                       uint64_t timeout_ms, Location loc);
ASTStmt* ast_workflow_cancel_stmt(Arena* arena, ASTExpr* target, Location loc);
ASTStmt* ast_workflow_choose_stmt(Arena* arena, ASTWorkflowChoiceArm* arms,
                                  size_t arm_count, Location loc);
ASTStmt* ast_workflow_for_each_stmt(Arena* arena, const char* item_name, size_t item_name_length,
                                    ASTExpr* collection, uint64_t max_concurrency,
                                    bool parallel_for, ASTStmt* body, Location loc);
ASTStmt* ast_workflow_map_stmt(Arena* arena, const char* item_name, size_t item_name_length,
                               ASTExpr* collection, const char* result_name,
                               size_t result_name_length, uint64_t max_concurrency,
                               ASTStmt* body, Location loc);
ASTStmt* ast_workflow_reduce_stmt(Arena* arena, ASTExpr* collection,
                                  const char* reducer_name, size_t reducer_name_length,
                                  const char* result_name, size_t result_name_length, Location loc);
ASTStmt* ast_if_stmt(Arena* arena, ASTExpr* cond, ASTStmt* then_br, ASTStmt* else_br, Location loc);
ASTStmt* ast_while_stmt(Arena* arena, ASTExpr* cond, ASTStmt* body, Location loc);
ASTStmt* ast_for_stmt(Arena* arena, ASTStmt* init, ASTExpr* cond, ASTExpr* inc, ASTStmt* body, Location loc);
ASTStmt* ast_for_in_stmt(Arena* arena, const char* var, size_t var_len, ASTExpr* iterable,
                          ASTExpr* range_end, bool range_inclusive, ASTStmt* body, Location loc);
ASTStmt* ast_for_in_stmt_pattern(Arena* arena, ASTPattern* pattern, ASTExpr* iterable,
                                   ASTExpr* range_end, bool range_inclusive, ASTStmt* body, Location loc);
ASTStmt* ast_return_stmt(Arena* arena, ASTExpr* value, Location loc);
ASTStmt* ast_throw_stmt(Arena* arena, ASTExpr* value, Location loc);
ASTStmt* ast_defer_stmt(Arena* arena, ASTStmt* body, Location loc);
ASTStmt* ast_break_stmt(Arena* arena, Location loc);
ASTStmt* ast_continue_stmt(Arena* arena, Location loc);
ASTStmt* ast_empty_stmt(Arena* arena, Location loc);
ASTStmt* ast_comptime_stmt(Arena* arena, ASTStmt* body, Location loc);
ASTStmt* ast_decl_stmt(Arena* arena, ASTDecl* decl, Location loc);
ASTStmt* ast_try_catch_stmt(Arena* arena, ASTStmt* try_body, ASTCatchClause* catch_clauses,
                            size_t catch_count, ASTStmt* finally_body, Location loc);

// Declaration constructors
ASTDecl* ast_var_decl(Arena* arena, const char* name, size_t len, ASTExpr* init, bool is_mutable, Location loc);
void ast_decl_set_binding_kind(ASTDecl* decl, ASTBindingKind kind);
ASTDecl* ast_func_decl(Arena* arena, const char* name, size_t len, ASTParam* params, size_t param_count,
                       ASTStmt* body, const char* ret_type, size_t ret_type_len, bool is_variadic,
                       bool is_operator, VJTokenType operator_token, const char* original_keyword,
                       size_t original_keyword_len, Location loc);
ASTDecl* ast_func_decl(Arena* arena, const char* name, size_t len, ASTParam* params, size_t param_count,
                       ASTStmt* body, const char* ret_type, size_t ret_type_len, bool is_variadic,
                       bool is_operator, ASTTokenKind operator_token, const char* original_keyword,
                       size_t original_keyword_len, Location loc);
ASTDecl* ast_func_decl_generic(Arena* arena, const char* name, size_t len,
                               ASTTypeParam* type_params, size_t type_param_count,
                               ASTParam* params, size_t param_count,
                               ASTStmt* body, ASTTypeExpr* return_type,
                               bool is_variadic, Location loc);
ASTDecl* ast_struct_decl(Arena* arena, const char* name, size_t len,
                         ASTTypeParam* type_params, size_t type_param_count,
                         ASTStructFieldDecl* fields, size_t field_count,
                         ASTDecl** methods, size_t method_count,
                         ASTPropertyAccessor* accessors, size_t accessor_count, Location loc);
ASTDecl* ast_destruct_decl(Arena* arena, ASTPattern* pattern, ASTExpr* init, bool is_mutable, Location loc);
ASTDecl* ast_macro_decl(Arena* arena, const char* name, size_t name_len,
                        ASTParam* params, size_t param_count, ASTStmt* body, Location loc);
ASTDecl* ast_enum_decl(Arena* arena, const char* name, size_t name_len,
                       ASTTypeParam* type_params, size_t type_param_count,
                       ASTEnumVariant* variants, size_t variant_count, Location loc);
ASTDecl* ast_impl_decl(Arena* arena, const char* type_name, size_t type_name_len,
                       ASTTypeParam* type_params, size_t type_param_count,
                       ASTTypeExpr* target_type,
                       const char* interface_name, size_t interface_name_len,
                       ASTTypeExpr* interface_type,
                       ASTDecl** methods, size_t method_count, Location loc);
ASTDecl* ast_interface_decl(Arena* arena, const char* name, size_t name_len,
                            ASTTypeParam* type_params, size_t type_param_count,
                            ASTTypeExpr** base_interfaces, size_t base_count,
                            ASTInterfaceMethod* methods, size_t method_count,
                            ASTInterfaceField* fields, size_t field_count, Location loc);
ASTDecl* ast_type_alias_decl(Arena* arena, const char* name, size_t name_len,
                             ASTTypeParam* type_params, size_t type_param_count,
                             ASTTypeExpr* aliased_type, Location loc);
ASTDecl* ast_module_decl(Arena* arena, const char* name, size_t name_len,
                         ASTDecl** declarations, size_t decl_count, Location loc);

// Type expression constructors
ASTTypeExpr* ast_type_primitive(Arena* arena, const char* name, size_t len, Location loc);
ASTTypeExpr* ast_type_named(Arena* arena, const char* name, size_t len, Location loc);
ASTTypeExpr* ast_type_generic_param(Arena* arena, const char* name, size_t len, Location loc);
ASTTypeExpr* ast_type_applied(Arena* arena, ASTTypeExpr* base, ASTTypeExpr** type_args, size_t arg_count, Location loc);
ASTTypeExpr* ast_type_array(Arena* arena, ASTTypeExpr* element_type, Location loc);
ASTTypeExpr* ast_type_fixed_array(Arena* arena, ASTTypeExpr* element_type,
                                  int64_t size, Location loc);
ASTTypeExpr* ast_type_function(Arena* arena, ASTTypeExpr** param_types, size_t param_count,
                               ASTTypeExpr* return_type, bool is_variadic, Location loc,
                               const char** param_names, size_t* param_name_lengths);
ASTTypeExpr* ast_type_nullable(Arena* arena, ASTTypeExpr* inner, Location loc);
ASTTypeExpr* ast_type_union(Arena* arena, ASTTypeExpr** members, size_t count, Location loc);
ASTTypeExpr* ast_type_pointer_expr(Arena* arena, ASTTypeExpr* pointee, Location loc);
ASTTypeExpr* ast_type_reference_expr(Arena* arena, ASTTypeExpr* referenced, Location loc);
void ast_bind_generic_type_params(ASTTypeExpr* type, ASTTypeParam* params, size_t param_count);
void ast_bind_generic_type_param_metadata(ASTTypeParam* params, size_t param_count);
void ast_bind_generic_type_param_metadata_in_scope(ASTTypeParam* params, size_t param_count,
                                                   ASTTypeParam* outer_params,
                                                   size_t outer_param_count);
void ast_bind_generic_type_params_to_decl(ASTDecl* decl, ASTTypeParam* params,
                                          size_t param_count);

// Type parameter constructors
ASTTypeParam* ast_type_param(Arena* arena, const char* name, size_t len,
                             ASTTypeExpr* constraint, ASTTypeExpr* default_type);

// Destructuring pattern constructors

// Program constructor
ASTProgram* ast_program_create(Arena* arena);
void ast_program_add_decl(ASTProgram* prog, ASTDecl* decl, Arena* arena);
void ast_program_add_stmt(ASTProgram* prog, ASTStmt* stmt, Arena* arena);
void ast_program_add_import(ASTProgram* prog, VJImportDecl* import, Arena* arena);
void ast_program_add_export(ASTProgram* prog, VJExportDecl* export_decl, Arena* arena);

// Import/Export declaration constructors
ASTDecl* ast_import_decl(Arena* arena, VJImportDecl* import, Location loc);
ASTDecl* ast_export_decl(Arena* arena, VJExportDecl* export_decl, Location loc);

// ============================================================================
// AST Utilities
// ============================================================================

/**
 * @brief Print AST to stdout (for debugging)
 */
void ast_print(const ASTProgram* program);
void ast_print_expr(const ASTExpr* expr, int indent);
void ast_print_stmt(const ASTStmt* stmt, int indent);
void ast_print_decl(const ASTDecl* decl, int indent);

/**
 * @brief Get expression type name as string
 */
const char* ast_expr_type_name(ASTExprType type);

/**
 * @brief Get statement type name as string
 */
const char* ast_stmt_type_name(ASTStmtType type);

/**
 * @brief Get declaration type name as string
 */
const char* ast_decl_type_name(ASTDeclType type);

[[nodiscard]] constexpr VJTokenType ast_legacy_token_type(ASTTokenKind type) noexcept {
    return static_cast<VJTokenType>(static_cast<int>(type));
}

[[nodiscard]] constexpr ASTTokenKind ast_token_kind(VJTokenType type) noexcept {
    return static_cast<ASTTokenKind>(static_cast<int>(type));
}

#endif // VJ_AST_H
