#include "vj/parser/vj_grammar_exprs_impl.hpp"

#define VJ_GRAMMAR_EXPR_WRAP(name) \
    GrammarRule* name##_impl(Arena* arena) { \
        return vj::parser::name##_cpp_impl(arena); \
    }

VJ_GRAMMAR_EXPR_WRAP(vj_rule_expr)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_assign_expr)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_logic_or)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_logic_and)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_equality)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_comparison)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_bit_or)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_bit_xor)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_bit_and)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_shift)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_additive)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_multiplicative)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_unary)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_postfix)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_primary)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_literal)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_array_literal)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_tuple_literal)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_struct_literal)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_object_literal)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_grouping_expr)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_lambda_expr)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_interpolated_string)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_match_expr)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_comptime_expr)
VJ_GRAMMAR_EXPR_WRAP(vj_rule_macro_call)

#undef VJ_GRAMMAR_EXPR_WRAP
