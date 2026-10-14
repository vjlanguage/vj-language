/**
 * @file vj_grammar.cpp
 * @brief VJ Language grammar - main file
 */

#include "vj/arena.hpp"
#include "vj/parser/vj_grammar_impl.hpp"
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
namespace vj::parser {

#include "vj/grammar.hpp"
#include "vj/vj_grammar.hpp"
#include <cstdio>
#include <cstring>

// ============================================================================
// Rule Name Lookup
// ============================================================================

const char* vj_rule_name_cpp_impl(VJRuleID rule_id) {
    static const char* const names[] = {
        [RULE_PROGRAM] = "program",
        [RULE_STATEMENT] = "statement",
        [RULE_VAR_DECL] = "var_decl",
        [RULE_VAR_DECL_NO_SEMI] = "var_decl_no_semi",
        [RULE_FUNC_DECL] = "func_decl",
        [RULE_STRUCT_DECL] = "struct_decl",
        [RULE_ENUM_DECL] = "enum_decl",
        [RULE_TRAIT_DECL] = "trait_decl",
        [RULE_IMPL_DECL] = "impl_decl",
        [RULE_TYPE_ALIAS] = "type_alias",
        [RULE_CONST_DECL] = "const_decl",
        [RULE_IMPORT_DECL] = "import_decl",
        [RULE_MODULE_DECL] = "module_decl",
        [RULE_EXPORT_DECL] = "export_decl",
        [RULE_MACRO_DECL] = "macro_decl",
        [RULE_IF_STMT] = "if_stmt",
        [RULE_WHILE_STMT] = "while_stmt",
        [RULE_FOR_STMT] = "for_stmt",
        [RULE_MATCH_STMT] = "match_stmt",
        [RULE_RETURN_STMT] = "return_stmt",
        [RULE_BREAK_STMT] = "break_stmt",
        [RULE_CONTINUE_STMT] = "continue_stmt",
        [RULE_DEFER_STMT] = "defer_stmt",
        [RULE_EXPR_STMT] = "expr_stmt",
        [RULE_BLOCK] = "block",
        [RULE_COMPTIME_STMT] = "comptime_stmt",
        [RULE_TRY_STMT] = "try_stmt",
        [RULE_THROW_STMT] = "throw_stmt",
        [RULE_EMPTY_STMT] = "empty_stmt",
        [RULE_EXPR] = "expr",
        [RULE_ASSIGN_EXPR] = "assign_expr",
        [RULE_LOGIC_OR] = "logic_or",
        [RULE_LOGIC_AND] = "logic_and",
        [RULE_EQUALITY] = "equality",
        [RULE_COMPARISON] = "comparison",
        [RULE_BIT_OR] = "bit_or",
        [RULE_BIT_XOR] = "bit_xor",
        [RULE_BIT_AND] = "bit_and",
        [RULE_SHIFT] = "shift",
        [RULE_ADDITIVE] = "additive",
        [RULE_MULTIPLICATIVE] = "multiplicative",
        [RULE_UNARY] = "unary",
        [RULE_POSTFIX] = "postfix",
        [RULE_PRIMARY] = "primary",
        [RULE_LITERAL] = "literal",
        [RULE_ARRAY_LITERAL] = "array_literal",
        [RULE_TUPLE_LITERAL] = "tuple_literal",
        [RULE_STRUCT_LITERAL] = "struct_literal",
        [RULE_OBJECT_LITERAL] = "object_literal",
        [RULE_GROUPING_EXPR] = "grouping_expr",
        [RULE_LAMBDA_EXPR] = "lambda_expr",
        [RULE_INTERPOLATED_STRING] = "interpolated_string",
        [RULE_MATCH_EXPR] = "match_expr",
        [RULE_COMPTIME_EXPR] = "comptime_expr",
        [RULE_MACRO_CALL] = "macro_call",
        [RULE_PATTERN] = "pattern",
        [RULE_PATTERN_PRIMARY] = "pattern_primary",
        [RULE_TUPLE_PATTERN] = "tuple_pattern",
        [RULE_ARRAY_PATTERN] = "array_pattern",
        [RULE_STRUCT_PATTERN] = "struct_pattern",
        [RULE_ENUM_PATTERN] = "enum_pattern",
        [RULE_OR_PATTERN] = "or_pattern",
        [RULE_TYPE] = "type",
        [RULE_TYPE_PRIMARY] = "type_primary",
        [RULE_FUNC_TYPE] = "func_type",
        [RULE_ARRAY_TYPE] = "array_type",
        [RULE_POINTER_TYPE] = "pointer_type",
        [RULE_OPTIONAL_TYPE] = "optional_type",
        [RULE_GENERIC_TYPE] = "generic_type",
        [RULE_FOR_INIT] = "for_init",
        [RULE_MATCH_ARM] = "match_arm",
        [RULE_PARAM_LIST] = "param_list",
        [RULE_PARAM] = "param",
        [RULE_GENERIC_PARAMS] = "generic_params",
        [RULE_GENERIC_ARGS] = "generic_args",
        [RULE_STRUCT_MEMBER] = "struct_member",
        [RULE_STRUCT_FIELD] = "struct_field",
        [RULE_ENUM_VARIANT] = "enum_variant",
        [RULE_TRAIT_ITEM] = "trait_item",
        [RULE_IMPL_ITEM] = "impl_item",
        [RULE_IDENTIFIER] = "identifier",
        [RULE_QUALIFIED_NAME] = "qualified_name",
        [RULE_VISIBILITY] = "visibility",
    };

    if (rule_id >= 0 && rule_id < RULE_COUNT) {
        return names[rule_id] ? names[rule_id] : "unknown";
    }
    return "invalid";
}

// ============================================================================
// Grammar Construction
// ============================================================================

Grammar* vj_grammar_create_cpp_impl(Arena* arena) {
    Grammar* grammar = grammar_create(arena);

    // Add all rules in order
    grammar_add_rule(grammar, vj_rule_program_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_statement_cpp_impl(arena));

    // Declarations
    grammar_add_rule(grammar, vj_rule_var_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_var_decl_no_semi_cpp_impl(arena));  // For for-loop init
    grammar_add_rule(grammar, vj_rule_func_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_struct_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_enum_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_trait_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_impl_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_type_alias_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_const_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_import_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_module_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_export_decl_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_macro_decl_cpp_impl(arena));

    // Statements
    grammar_add_rule(grammar, vj_rule_if_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_while_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_for_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_match_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_return_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_break_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_continue_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_defer_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_expr_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_block_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_comptime_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_try_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_throw_stmt_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_empty_stmt_cpp_impl(arena));

    // Expressions
    grammar_add_rule(grammar, vj_rule_expr_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_assign_expr_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_logic_or_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_logic_and_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_equality_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_comparison_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_bit_or_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_bit_xor_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_bit_and_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_shift_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_additive_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_multiplicative_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_unary_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_postfix_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_primary_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_literal_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_array_literal_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_tuple_literal_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_struct_literal_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_object_literal_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_grouping_expr_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_lambda_expr_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_interpolated_string_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_match_expr_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_comptime_expr_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_macro_call_cpp_impl(arena));

    // Types
    grammar_add_rule(grammar, vj_rule_type_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_type_primary_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_func_type_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_array_type_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_pointer_type_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_optional_type_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_generic_type_cpp_impl(arena));

    // Patterns
    grammar_add_rule(grammar, vj_rule_pattern_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_pattern_primary_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_tuple_pattern_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_array_pattern_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_struct_pattern_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_enum_pattern_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_or_pattern_cpp_impl(arena));

    // Components
    grammar_add_rule(grammar, vj_rule_identifier_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_qualified_name_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_for_init_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_param_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_param_list_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_generic_params_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_generic_args_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_trait_item_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_impl_item_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_match_arm_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_visibility_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_struct_member_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_struct_field_cpp_impl(arena));
    grammar_add_rule(grammar, vj_rule_enum_variant_cpp_impl(arena));

    // Compute first/follow sets
    grammar_compute_sets(grammar);

    return grammar;
}

// ============================================================================
// Utilities
// ============================================================================

void vj_grammar_print_cpp_impl(Grammar* grammar) {
    printf("VJ Language Grammar\n");
    printf("===================\n\n");
    grammar_print(grammar);
}

bool vj_grammar_validate_cpp_impl(Grammar* grammar) {
    return grammar_validate(grammar);
}

}  // namespace vj::parser
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
