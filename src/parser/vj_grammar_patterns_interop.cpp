#include "vj/parser/vj_grammar_patterns_impl.hpp"

GrammarRule* vj_rule_pattern_impl(Arena* arena) {
    return vj::parser::vj_rule_pattern_cpp_impl(arena);
}
GrammarRule* vj_rule_or_pattern_impl(Arena* arena) {
    return vj::parser::vj_rule_or_pattern_cpp_impl(arena);
}
GrammarRule* vj_rule_pattern_primary_impl(Arena* arena) {
    return vj::parser::vj_rule_pattern_primary_cpp_impl(arena);
}
GrammarRule* vj_rule_tuple_pattern_impl(Arena* arena) {
    return vj::parser::vj_rule_tuple_pattern_cpp_impl(arena);
}
GrammarRule* vj_rule_array_pattern_impl(Arena* arena) {
    return vj::parser::vj_rule_array_pattern_cpp_impl(arena);
}
GrammarRule* vj_rule_struct_pattern_impl(Arena* arena) {
    return vj::parser::vj_rule_struct_pattern_cpp_impl(arena);
}
GrammarRule* vj_rule_enum_pattern_impl(Arena* arena) {
    return vj::parser::vj_rule_enum_pattern_cpp_impl(arena);
}
