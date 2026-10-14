#include "vj/parser/vj_grammar_core_impl.hpp"

#define VJ_GRAMMAR_CORE_WRAP(name) \
    GrammarRule* name##_impl(Arena* arena) { \
        return vj::parser::name##_cpp_impl(arena); \
    }

VJ_GRAMMAR_CORE_WRAP(vj_rule_program)
VJ_GRAMMAR_CORE_WRAP(vj_rule_statement)
VJ_GRAMMAR_CORE_WRAP(vj_rule_identifier)
VJ_GRAMMAR_CORE_WRAP(vj_rule_qualified_name)
VJ_GRAMMAR_CORE_WRAP(vj_rule_visibility)

#undef VJ_GRAMMAR_CORE_WRAP
