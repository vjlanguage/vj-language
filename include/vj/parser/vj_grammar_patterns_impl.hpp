#pragma once

#include "vj/grammar.hpp"

namespace vj::parser {

GrammarRule* vj_rule_pattern_cpp_impl(Arena* arena);
GrammarRule* vj_rule_or_pattern_cpp_impl(Arena* arena);
GrammarRule* vj_rule_pattern_primary_cpp_impl(Arena* arena);
GrammarRule* vj_rule_tuple_pattern_cpp_impl(Arena* arena);
GrammarRule* vj_rule_array_pattern_cpp_impl(Arena* arena);
GrammarRule* vj_rule_struct_pattern_cpp_impl(Arena* arena);
GrammarRule* vj_rule_enum_pattern_cpp_impl(Arena* arena);

}  // namespace vj::parser
