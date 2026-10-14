/**
 * @file vj_grammar.hpp
 * @brief VJ Language grammar definition for LL(*) parser
 *
 * Defines the complete grammar for the VJ programming language using
 * the grammar representation API. This includes all rules for statements,
 * expressions, declarations, types, and patterns.
 */

#ifndef VJ_VJ_GRAMMAR_HPP
#define VJ_VJ_GRAMMAR_HPP

#include "vj/grammar.hpp"
#include "vj/arena.hpp"

// ============================================================================
// Rule IDs
// ============================================================================

enum VJRuleID {
    // Top level
    RULE_PROGRAM = 0,
    RULE_STATEMENT,

    // Declarations
    RULE_VAR_DECL,
    RULE_VAR_DECL_NO_SEMI,  // Variable declaration without trailing semicolon (for for-loops)
    RULE_FUNC_DECL,
    RULE_STRUCT_DECL,
    RULE_ENUM_DECL,
    RULE_TRAIT_DECL,
    RULE_IMPL_DECL,
    RULE_TYPE_ALIAS,
    RULE_CONST_DECL,
    RULE_IMPORT_DECL,
    RULE_MODULE_DECL,
    RULE_EXPORT_DECL,
    RULE_MACRO_DECL,

    // Statements
    RULE_IF_STMT,
    RULE_WHILE_STMT,
    RULE_FOR_STMT,
    RULE_MATCH_STMT,
    RULE_RETURN_STMT,
    RULE_BREAK_STMT,
    RULE_CONTINUE_STMT,
    RULE_DEFER_STMT,
    RULE_EXPR_STMT,
    RULE_BLOCK,
    RULE_COMPTIME_STMT,
    RULE_TRY_STMT,
    RULE_THROW_STMT,
    RULE_EMPTY_STMT,

    // Expressions (precedence hierarchy)
    RULE_EXPR,
    RULE_ASSIGN_EXPR,
    RULE_LOGIC_OR,
    RULE_LOGIC_AND,
    RULE_EQUALITY,
    RULE_COMPARISON,
    RULE_BIT_OR,
    RULE_BIT_XOR,
    RULE_BIT_AND,
    RULE_SHIFT,
    RULE_ADDITIVE,
    RULE_MULTIPLICATIVE,
    RULE_UNARY,
    RULE_POSTFIX,
    RULE_PRIMARY,

    // Expression components
    RULE_LITERAL,
    RULE_ARRAY_LITERAL,
    RULE_TUPLE_LITERAL,
    RULE_STRUCT_LITERAL,
    RULE_OBJECT_LITERAL,
    RULE_GROUPING_EXPR,
    RULE_LAMBDA_EXPR,
    RULE_INTERPOLATED_STRING,
    RULE_MATCH_EXPR,
    RULE_COMPTIME_EXPR,
    RULE_MACRO_CALL,

    // Patterns
    RULE_PATTERN,
    RULE_PATTERN_PRIMARY,
    RULE_TUPLE_PATTERN,
    RULE_ARRAY_PATTERN,
    RULE_STRUCT_PATTERN,
    RULE_ENUM_PATTERN,
    RULE_OR_PATTERN,

    // Types
    RULE_TYPE,
    RULE_TYPE_PRIMARY,
    RULE_FUNC_TYPE,
    RULE_ARRAY_TYPE,
    RULE_POINTER_TYPE,
    RULE_OPTIONAL_TYPE,
    RULE_GENERIC_TYPE,

    // Control flow components
    RULE_FOR_INIT,
    RULE_MATCH_ARM,

    // Parameters and arguments
    RULE_PARAM_LIST,
    RULE_PARAM,
    RULE_GENERIC_PARAMS,
    RULE_GENERIC_ARGS,

    // Struct/Enum components
    RULE_STRUCT_MEMBER,
    RULE_STRUCT_FIELD,
    RULE_ENUM_VARIANT,
    RULE_TRAIT_ITEM,
    RULE_IMPL_ITEM,

    // Misc
    RULE_IDENTIFIER,
    RULE_QUALIFIED_NAME,
    RULE_VISIBILITY,

    RULE_COUNT
};

// ============================================================================
// Grammar Construction
// ============================================================================

/**
 * @brief Build the complete VJ language grammar
 *
 * Creates all grammar rules, alternatives, and elements for the VJ language.
 * The grammar is allocated using the provided arena.
 *
 * @param arena Arena for allocations
 * @return Complete VJ grammar
 */
Grammar* vj_grammar_create(Arena* arena);

/** Return the process-wide immutable VJ grammar used by parser sessions. */
Grammar* vj_grammar_shared(void);

// ============================================================================
// Individual Rule Constructors
// ============================================================================
// These are exposed for testing and documentation purposes

// Top level
GrammarRule* vj_rule_program(Arena* arena);
GrammarRule* vj_rule_statement(Arena* arena);

// Declarations
GrammarRule* vj_rule_var_decl(Arena* arena);
GrammarRule* vj_rule_var_decl_no_semi(Arena* arena);  // For for-loop init
GrammarRule* vj_rule_func_decl(Arena* arena);
GrammarRule* vj_rule_struct_decl(Arena* arena);
GrammarRule* vj_rule_enum_decl(Arena* arena);
GrammarRule* vj_rule_trait_decl(Arena* arena);
GrammarRule* vj_rule_impl_decl(Arena* arena);
GrammarRule* vj_rule_type_alias(Arena* arena);
GrammarRule* vj_rule_const_decl(Arena* arena);
GrammarRule* vj_rule_import_decl(Arena* arena);
GrammarRule* vj_rule_module_decl(Arena* arena);
GrammarRule* vj_rule_export_decl(Arena* arena);
GrammarRule* vj_rule_macro_decl(Arena* arena);

// Statements
GrammarRule* vj_rule_if_stmt(Arena* arena);
GrammarRule* vj_rule_while_stmt(Arena* arena);
GrammarRule* vj_rule_for_stmt(Arena* arena);
GrammarRule* vj_rule_match_stmt(Arena* arena);
GrammarRule* vj_rule_return_stmt(Arena* arena);
GrammarRule* vj_rule_break_stmt(Arena* arena);
GrammarRule* vj_rule_continue_stmt(Arena* arena);
GrammarRule* vj_rule_defer_stmt(Arena* arena);
GrammarRule* vj_rule_expr_stmt(Arena* arena);
GrammarRule* vj_rule_block(Arena* arena);
GrammarRule* vj_rule_comptime_stmt(Arena* arena);
GrammarRule* vj_rule_try_stmt(Arena* arena);
GrammarRule* vj_rule_throw_stmt(Arena* arena);
GrammarRule* vj_rule_empty_stmt(Arena* arena);

// Expressions
GrammarRule* vj_rule_expr(Arena* arena);
GrammarRule* vj_rule_assign_expr(Arena* arena);
GrammarRule* vj_rule_logic_or(Arena* arena);
GrammarRule* vj_rule_logic_and(Arena* arena);
GrammarRule* vj_rule_equality(Arena* arena);
GrammarRule* vj_rule_comparison(Arena* arena);
GrammarRule* vj_rule_bit_or(Arena* arena);
GrammarRule* vj_rule_bit_xor(Arena* arena);
GrammarRule* vj_rule_bit_and(Arena* arena);
GrammarRule* vj_rule_shift(Arena* arena);
GrammarRule* vj_rule_additive(Arena* arena);
GrammarRule* vj_rule_multiplicative(Arena* arena);
GrammarRule* vj_rule_unary(Arena* arena);
GrammarRule* vj_rule_postfix(Arena* arena);
GrammarRule* vj_rule_primary(Arena* arena);

// Expression components
GrammarRule* vj_rule_literal(Arena* arena);
GrammarRule* vj_rule_array_literal(Arena* arena);
GrammarRule* vj_rule_tuple_literal(Arena* arena);
GrammarRule* vj_rule_struct_literal(Arena* arena);
GrammarRule* vj_rule_object_literal(Arena* arena);
GrammarRule* vj_rule_grouping_expr(Arena* arena);
GrammarRule* vj_rule_lambda_expr(Arena* arena);
GrammarRule* vj_rule_interpolated_string(Arena* arena);
GrammarRule* vj_rule_match_expr(Arena* arena);
GrammarRule* vj_rule_comptime_expr(Arena* arena);
GrammarRule* vj_rule_macro_call(Arena* arena);

// Patterns
GrammarRule* vj_rule_pattern(Arena* arena);
GrammarRule* vj_rule_pattern_primary(Arena* arena);
GrammarRule* vj_rule_tuple_pattern(Arena* arena);
GrammarRule* vj_rule_array_pattern(Arena* arena);
GrammarRule* vj_rule_struct_pattern(Arena* arena);
GrammarRule* vj_rule_enum_pattern(Arena* arena);
GrammarRule* vj_rule_or_pattern(Arena* arena);

// Types
GrammarRule* vj_rule_type(Arena* arena);
GrammarRule* vj_rule_type_primary(Arena* arena);
GrammarRule* vj_rule_func_type(Arena* arena);
GrammarRule* vj_rule_array_type(Arena* arena);
GrammarRule* vj_rule_pointer_type(Arena* arena);
GrammarRule* vj_rule_optional_type(Arena* arena);
GrammarRule* vj_rule_generic_type(Arena* arena);

// Components
GrammarRule* vj_rule_for_init(Arena* arena);
GrammarRule* vj_rule_match_arm(Arena* arena);
GrammarRule* vj_rule_param_list(Arena* arena);
GrammarRule* vj_rule_param(Arena* arena);
GrammarRule* vj_rule_generic_params(Arena* arena);
GrammarRule* vj_rule_generic_args(Arena* arena);
GrammarRule* vj_rule_struct_field(Arena* arena);
GrammarRule* vj_rule_struct_member(Arena* arena);
GrammarRule* vj_rule_enum_variant(Arena* arena);
GrammarRule* vj_rule_trait_item(Arena* arena);
GrammarRule* vj_rule_impl_item(Arena* arena);

// Misc
GrammarRule* vj_rule_identifier(Arena* arena);
GrammarRule* vj_rule_qualified_name(Arena* arena);
GrammarRule* vj_rule_visibility(Arena* arena);

// ============================================================================
// AST Action Functions
// ============================================================================
// These functions build AST nodes from matched grammar elements

ASTNode* action_build_program(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_program_with_statement_flags(LLStarParser* parser,
                                                    ASTNode** elements,
                                                    const bool* statement_flags,
                                                    int count);
ASTNode* action_build_var_decl(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_func_decl(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_struct_decl(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_struct_field(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_type_alias_decl(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_const_decl(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_module_decl(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_param_list(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_param(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_generic_params(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_generic_args(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_trait_item(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_impl_item(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_trait_decl(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_impl_decl(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_if_stmt(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_while_stmt(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_for_c_style(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_for_in(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_match_stmt(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_match_arm(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_return_stmt(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_break_stmt(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_continue_stmt(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_expr_stmt(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_block(LLStarParser* parser, ASTNode** elements, int count);

// Expression actions
ASTNode* action_build_binary_chain(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_unary(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_call(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_index(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_field(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_literal(LLStarParser* parser, ASTNode** elements, int count);
ASTNode* action_build_identifier(LLStarParser* parser, ASTNode** elements, int count);

// Type actions
// ============================================================================
// Grammar Utilities
// ============================================================================

/**
 * @brief Get rule name by ID
 */
const char* vj_rule_name(VJRuleID rule_id);

/**
 * @brief Print VJ grammar (for debugging)
 */
void vj_grammar_print(Grammar* grammar);

/**
 * @brief Validate VJ grammar
 */
bool vj_grammar_validate(Grammar* grammar);

#endif // VJ_VJ_GRAMMAR_H
