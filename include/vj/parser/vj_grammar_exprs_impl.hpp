#pragma once

#include "vj/grammar.hpp"

namespace vj::parser {

GrammarRule* vj_rule_expr_cpp_impl(Arena* arena);
GrammarRule* vj_rule_assign_expr_cpp_impl(Arena* arena);
GrammarRule* vj_rule_logic_or_cpp_impl(Arena* arena);
GrammarRule* vj_rule_logic_and_cpp_impl(Arena* arena);
GrammarRule* vj_rule_equality_cpp_impl(Arena* arena);
GrammarRule* vj_rule_comparison_cpp_impl(Arena* arena);
GrammarRule* vj_rule_bit_or_cpp_impl(Arena* arena);
GrammarRule* vj_rule_bit_xor_cpp_impl(Arena* arena);
GrammarRule* vj_rule_bit_and_cpp_impl(Arena* arena);
GrammarRule* vj_rule_shift_cpp_impl(Arena* arena);
GrammarRule* vj_rule_additive_cpp_impl(Arena* arena);
GrammarRule* vj_rule_multiplicative_cpp_impl(Arena* arena);
GrammarRule* vj_rule_unary_cpp_impl(Arena* arena);
GrammarRule* vj_rule_postfix_cpp_impl(Arena* arena);
GrammarRule* vj_rule_primary_cpp_impl(Arena* arena);
GrammarRule* vj_rule_literal_cpp_impl(Arena* arena);
GrammarRule* vj_rule_array_literal_cpp_impl(Arena* arena);
GrammarRule* vj_rule_tuple_literal_cpp_impl(Arena* arena);
GrammarRule* vj_rule_struct_literal_cpp_impl(Arena* arena);
GrammarRule* vj_rule_object_literal_cpp_impl(Arena* arena);
GrammarRule* vj_rule_grouping_expr_cpp_impl(Arena* arena);
GrammarRule* vj_rule_lambda_expr_cpp_impl(Arena* arena);
GrammarRule* vj_rule_interpolated_string_cpp_impl(Arena* arena);
GrammarRule* vj_rule_match_expr_cpp_impl(Arena* arena);
GrammarRule* vj_rule_comptime_expr_cpp_impl(Arena* arena);
GrammarRule* vj_rule_macro_call_cpp_impl(Arena* arena);

}  // namespace vj::parser
