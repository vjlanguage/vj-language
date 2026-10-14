#include "vj/vj_grammar.hpp"
#include "vj/parser/vj_grammar_actions_impl.hpp"

ASTNode* action_build_program_with_statement_flags(LLStarParser* parser,
                                                    ASTNode** elements,
                                                    const bool* statement_flags,
                                                    int count) {
    return vj::parser::action_build_program_with_statement_flags_cpp_impl(
        parser, elements, statement_flags, count);
}

#define VJ_ACTION_WRAP(name) \
    ASTNode* name(LLStarParser* parser, ASTNode** elements, int count) { \
        return vj::parser::name##_cpp_impl(parser, elements, count); \
    }

VJ_ACTION_WRAP(action_build_program)
VJ_ACTION_WRAP(action_build_var_decl)
VJ_ACTION_WRAP(action_build_func_decl)
VJ_ACTION_WRAP(action_build_struct_field)
VJ_ACTION_WRAP(action_build_struct_decl)
VJ_ACTION_WRAP(action_build_type_alias_decl)
VJ_ACTION_WRAP(action_build_const_decl)
VJ_ACTION_WRAP(action_build_module_decl)
VJ_ACTION_WRAP(action_build_param_list)
VJ_ACTION_WRAP(action_build_param)
VJ_ACTION_WRAP(action_build_generic_params)
VJ_ACTION_WRAP(action_build_generic_args)
VJ_ACTION_WRAP(action_build_trait_item)
VJ_ACTION_WRAP(action_build_impl_item)
VJ_ACTION_WRAP(action_build_trait_decl)
VJ_ACTION_WRAP(action_build_impl_decl)
VJ_ACTION_WRAP(action_build_if_stmt)
VJ_ACTION_WRAP(action_build_while_stmt)
VJ_ACTION_WRAP(action_build_for_c_style)
VJ_ACTION_WRAP(action_build_for_in)
VJ_ACTION_WRAP(action_build_match_arm)
VJ_ACTION_WRAP(action_build_match_stmt)
VJ_ACTION_WRAP(action_build_return_stmt)
VJ_ACTION_WRAP(action_build_break_stmt)
VJ_ACTION_WRAP(action_build_continue_stmt)
VJ_ACTION_WRAP(action_build_expr_stmt)
VJ_ACTION_WRAP(action_build_block)
VJ_ACTION_WRAP(action_build_binary_chain)
VJ_ACTION_WRAP(action_build_unary)
VJ_ACTION_WRAP(action_build_call)
VJ_ACTION_WRAP(action_build_index)
VJ_ACTION_WRAP(action_build_field)
VJ_ACTION_WRAP(action_build_literal)
VJ_ACTION_WRAP(action_build_identifier)

#undef VJ_ACTION_WRAP
