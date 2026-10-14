#pragma once

#include "vj/vj_grammar.hpp"

#define VJ_GRAMMAR_RULES(X) \
    X(vj_rule_program) \
    X(vj_rule_statement) \
    X(vj_rule_var_decl) \
    X(vj_rule_var_decl_no_semi) \
    X(vj_rule_func_decl) \
    X(vj_rule_struct_decl) \
    X(vj_rule_enum_decl) \
    X(vj_rule_trait_decl) \
    X(vj_rule_impl_decl) \
    X(vj_rule_type_alias) \
    X(vj_rule_const_decl) \
    X(vj_rule_import_decl) \
    X(vj_rule_module_decl) \
    X(vj_rule_export_decl) \
    X(vj_rule_macro_decl) \
    X(vj_rule_if_stmt) \
    X(vj_rule_while_stmt) \
    X(vj_rule_for_stmt) \
    X(vj_rule_match_stmt) \
    X(vj_rule_return_stmt) \
    X(vj_rule_break_stmt) \
    X(vj_rule_continue_stmt) \
    X(vj_rule_defer_stmt) \
    X(vj_rule_expr_stmt) \
    X(vj_rule_block) \
    X(vj_rule_comptime_stmt) \
    X(vj_rule_try_stmt) \
    X(vj_rule_throw_stmt) \
    X(vj_rule_empty_stmt) \
    X(vj_rule_expr) \
    X(vj_rule_assign_expr) \
    X(vj_rule_logic_or) \
    X(vj_rule_logic_and) \
    X(vj_rule_equality) \
    X(vj_rule_comparison) \
    X(vj_rule_bit_or) \
    X(vj_rule_bit_xor) \
    X(vj_rule_bit_and) \
    X(vj_rule_shift) \
    X(vj_rule_additive) \
    X(vj_rule_multiplicative) \
    X(vj_rule_unary) \
    X(vj_rule_postfix) \
    X(vj_rule_primary) \
    X(vj_rule_literal) \
    X(vj_rule_array_literal) \
    X(vj_rule_tuple_literal) \
    X(vj_rule_struct_literal) \
    X(vj_rule_object_literal) \
    X(vj_rule_grouping_expr) \
    X(vj_rule_lambda_expr) \
    X(vj_rule_interpolated_string) \
    X(vj_rule_match_expr) \
    X(vj_rule_comptime_expr) \
    X(vj_rule_macro_call) \
    X(vj_rule_pattern) \
    X(vj_rule_pattern_primary) \
    X(vj_rule_tuple_pattern) \
    X(vj_rule_array_pattern) \
    X(vj_rule_struct_pattern) \
    X(vj_rule_enum_pattern) \
    X(vj_rule_or_pattern) \
    X(vj_rule_type) \
    X(vj_rule_type_primary) \
    X(vj_rule_func_type) \
    X(vj_rule_array_type) \
    X(vj_rule_pointer_type) \
    X(vj_rule_optional_type) \
    X(vj_rule_generic_type) \
    X(vj_rule_identifier) \
    X(vj_rule_qualified_name) \
    X(vj_rule_for_init) \
    X(vj_rule_param) \
    X(vj_rule_param_list) \
    X(vj_rule_generic_params) \
    X(vj_rule_generic_args) \
    X(vj_rule_trait_item) \
    X(vj_rule_impl_item) \
    X(vj_rule_match_arm) \
    X(vj_rule_visibility) \
    X(vj_rule_struct_field) \
    X(vj_rule_struct_member) \
    X(vj_rule_enum_variant)

namespace vj::parser {

#define VJ_DECLARE_GRAMMAR_RULE(name) GrammarRule* name##_cpp_impl(Arena* arena);
VJ_GRAMMAR_RULES(VJ_DECLARE_GRAMMAR_RULE)
#undef VJ_DECLARE_GRAMMAR_RULE

const char* vj_rule_name_cpp_impl(VJRuleID rule_id);
Grammar* vj_grammar_create_cpp_impl(Arena* arena);
void vj_grammar_print_cpp_impl(Grammar* grammar);
bool vj_grammar_validate_cpp_impl(Grammar* grammar);

}  // namespace vj::parser
