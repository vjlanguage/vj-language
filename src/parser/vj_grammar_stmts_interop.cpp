#include "vj/parser/vj_grammar_stmts_impl.hpp"

#define VJ_GRAMMAR_STMT_WRAP(name) \
    GrammarRule* name##_impl(Arena* arena) { \
        return vj::parser::name##_cpp_impl(arena); \
    }

VJ_GRAMMAR_STMT_WRAP(vj_rule_if_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_while_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_for_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_for_init)
VJ_GRAMMAR_STMT_WRAP(vj_rule_match_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_match_arm)
VJ_GRAMMAR_STMT_WRAP(vj_rule_return_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_break_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_continue_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_defer_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_expr_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_block)
VJ_GRAMMAR_STMT_WRAP(vj_rule_comptime_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_try_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_throw_stmt)
VJ_GRAMMAR_STMT_WRAP(vj_rule_empty_stmt)

#undef VJ_GRAMMAR_STMT_WRAP
