#pragma once

#include "vj/grammar.hpp"

namespace vj::parser {

GrammarRule* vj_rule_var_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_var_decl_no_semi_cpp_impl(Arena* arena);
GrammarRule* vj_rule_func_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_param_list_cpp_impl(Arena* arena);
GrammarRule* vj_rule_param_cpp_impl(Arena* arena);
GrammarRule* vj_rule_struct_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_struct_member_cpp_impl(Arena* arena);
GrammarRule* vj_rule_struct_field_cpp_impl(Arena* arena);
GrammarRule* vj_rule_enum_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_enum_variant_cpp_impl(Arena* arena);
GrammarRule* vj_rule_trait_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_impl_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_type_alias_cpp_impl(Arena* arena);
GrammarRule* vj_rule_const_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_import_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_module_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_export_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_macro_decl_cpp_impl(Arena* arena);
GrammarRule* vj_rule_generic_params_cpp_impl(Arena* arena);
GrammarRule* vj_rule_generic_args_cpp_impl(Arena* arena);
GrammarRule* vj_rule_trait_item_cpp_impl(Arena* arena);
GrammarRule* vj_rule_impl_item_cpp_impl(Arena* arena);

}  // namespace vj::parser
