#include "vj/parser/vj_grammar_impl.hpp"

#include <cstdlib>
#include <mutex>

namespace {

Arena* shared_grammar_arena = nullptr;
Grammar* shared_grammar = nullptr;

void destroy_shared_grammar_arena() {
    arena_destroy(shared_grammar_arena);
    shared_grammar_arena = nullptr;
    shared_grammar = nullptr;
}

}  // namespace

#define VJ_GRAMMAR_RULE_FORWARD(name) \
    GrammarRule* name(Arena* arena) { return vj::parser::name##_cpp_impl(arena); }
VJ_GRAMMAR_RULES(VJ_GRAMMAR_RULE_FORWARD)
#undef VJ_GRAMMAR_RULE_FORWARD

const char* vj_rule_name(VJRuleID rule_id) {
    return vj::parser::vj_rule_name_cpp_impl(rule_id);
}

Grammar* vj_grammar_create(Arena* arena) {
    return vj::parser::vj_grammar_create_cpp_impl(arena);
}

Grammar* vj_grammar_shared(void) {
    static std::once_flag initialization;
    std::call_once(initialization, [] {
        shared_grammar_arena = arena_create(64U * 1024U);
        if (!shared_grammar_arena) return;
        shared_grammar = vj::parser::vj_grammar_create_cpp_impl(shared_grammar_arena);
        if (!shared_grammar) {
            arena_destroy(shared_grammar_arena);
            shared_grammar_arena = nullptr;
            return;
        }
        (void)std::atexit(destroy_shared_grammar_arena);
    });
    return shared_grammar;
}

void vj_grammar_print(Grammar* grammar) {
    vj::parser::vj_grammar_print_cpp_impl(grammar);
}

bool vj_grammar_validate(Grammar* grammar) {
    return vj::parser::vj_grammar_validate_cpp_impl(grammar);
}
