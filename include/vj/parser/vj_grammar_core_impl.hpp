#pragma once

#include "vj/grammar.hpp"

namespace vj::parser {

GrammarRule* vj_rule_program_cpp_impl(Arena* arena);
GrammarRule* vj_rule_statement_cpp_impl(Arena* arena);
GrammarRule* vj_rule_identifier_cpp_impl(Arena* arena);
GrammarRule* vj_rule_qualified_name_cpp_impl(Arena* arena);
GrammarRule* vj_rule_visibility_cpp_impl(Arena* arena);

}  // namespace vj::parser
