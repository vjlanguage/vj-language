#include "vj/parser/vj_grammar_decls_impl.hpp"

#define VJ_GRAMMAR_DECL_WRAP(name) \
    GrammarRule* name##_impl(Arena* arena) { \
        return vj::parser::name##_cpp_impl(arena); \
    }

VJ_GRAMMAR_DECL_WRAP(vj_rule_var_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_var_decl_no_semi)
VJ_GRAMMAR_DECL_WRAP(vj_rule_func_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_param_list)
VJ_GRAMMAR_DECL_WRAP(vj_rule_param)
VJ_GRAMMAR_DECL_WRAP(vj_rule_struct_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_struct_member)
VJ_GRAMMAR_DECL_WRAP(vj_rule_struct_field)
VJ_GRAMMAR_DECL_WRAP(vj_rule_enum_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_enum_variant)
VJ_GRAMMAR_DECL_WRAP(vj_rule_trait_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_impl_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_type_alias)
VJ_GRAMMAR_DECL_WRAP(vj_rule_const_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_import_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_module_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_export_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_macro_decl)
VJ_GRAMMAR_DECL_WRAP(vj_rule_generic_params)
VJ_GRAMMAR_DECL_WRAP(vj_rule_generic_args)
VJ_GRAMMAR_DECL_WRAP(vj_rule_trait_item)
VJ_GRAMMAR_DECL_WRAP(vj_rule_impl_item)

#undef VJ_GRAMMAR_DECL_WRAP
