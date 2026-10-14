#include "vj/parser/vj_grammar_types_impl.hpp"

GrammarRule* vj_rule_type_impl(Arena* arena) {
    return vj::parser::vj_rule_type_cpp_impl(arena);
}
GrammarRule* vj_rule_type_primary_impl(Arena* arena) {
    return vj::parser::vj_rule_type_primary_cpp_impl(arena);
}
GrammarRule* vj_rule_func_type_impl(Arena* arena) {
    return vj::parser::vj_rule_func_type_cpp_impl(arena);
}
GrammarRule* vj_rule_array_type_impl(Arena* arena) {
    return vj::parser::vj_rule_array_type_cpp_impl(arena);
}
GrammarRule* vj_rule_pointer_type_impl(Arena* arena) {
    return vj::parser::vj_rule_pointer_type_cpp_impl(arena);
}
GrammarRule* vj_rule_optional_type_impl(Arena* arena) {
    return vj::parser::vj_rule_optional_type_cpp_impl(arena);
}
GrammarRule* vj_rule_generic_type_impl(Arena* arena) {
    return vj::parser::vj_rule_generic_type_cpp_impl(arena);
}
