#pragma once

#include "vj/grammar.hpp"

namespace vj::parser {

GrammarRule* vj_rule_type_cpp_impl(Arena* arena);
GrammarRule* vj_rule_type_primary_cpp_impl(Arena* arena);
GrammarRule* vj_rule_func_type_cpp_impl(Arena* arena);
GrammarRule* vj_rule_array_type_cpp_impl(Arena* arena);
GrammarRule* vj_rule_pointer_type_cpp_impl(Arena* arena);
GrammarRule* vj_rule_optional_type_cpp_impl(Arena* arena);
GrammarRule* vj_rule_generic_type_cpp_impl(Arena* arena);

}  // namespace vj::parser
