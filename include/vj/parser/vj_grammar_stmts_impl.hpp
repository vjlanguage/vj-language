#pragma once

#include "vj/grammar.hpp"

namespace vj::parser {

GrammarRule* vj_rule_if_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_while_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_for_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_for_init_cpp_impl(Arena* arena);
GrammarRule* vj_rule_match_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_match_arm_cpp_impl(Arena* arena);
GrammarRule* vj_rule_return_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_break_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_continue_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_defer_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_expr_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_block_cpp_impl(Arena* arena);
GrammarRule* vj_rule_comptime_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_try_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_throw_stmt_cpp_impl(Arena* arena);
GrammarRule* vj_rule_empty_stmt_cpp_impl(Arena* arena);

}  // namespace vj::parser
