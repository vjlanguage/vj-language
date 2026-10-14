#include "vj/grammar.hpp"
#include "vj/grammar_view.hpp"
#include "vj/parser/grammar_impl.hpp"

#define VJ_GRAMMAR_WRAP(ret, name, params, args) \
    ret name params { return vj::parser::name##_impl args; }

VJ_GRAMMAR_WRAP(Grammar*, grammar_create, (Arena* arena), (arena))
VJ_GRAMMAR_WRAP(int, grammar_add_rule, (Grammar* grammar, GrammarRule* rule), (grammar, rule))
VJ_GRAMMAR_WRAP(GrammarRule*, grammar_find_rule, (Grammar* grammar, const char* name), (grammar, name))
VJ_GRAMMAR_WRAP(GrammarRule*, grammar_get_rule, (Grammar* grammar, int rule_id), (grammar, rule_id))
VJ_GRAMMAR_WRAP(void, grammar_destroy, (Grammar* grammar), (grammar))
VJ_GRAMMAR_WRAP(GrammarRule*, rule_create, (Arena* arena, const char* name, int rule_id), (arena, name, rule_id))
VJ_GRAMMAR_WRAP(void, rule_add_alternative, (GrammarRule* rule, Alternative* alt), (rule, alt))
VJ_GRAMMAR_WRAP(void, rule_set_direct_action, (GrammarRule* rule, RuleDirectActionFn action), (rule, action))
VJ_GRAMMAR_WRAP(GrammarRule*, rule_new, (Arena* arena, const char* name, int alt_count, Alternative** alts), (arena, name, alt_count, alts))
VJ_GRAMMAR_WRAP(Alternative*, alternative_create, (Arena* arena), (arena))
VJ_GRAMMAR_WRAP(void, alternative_add, (Alternative* alt, RuleElement* element), (alt, element))
VJ_GRAMMAR_WRAP(void, alternative_set_action, (Alternative* alt, ActionFn action), (alt, action))
VJ_GRAMMAR_WRAP(void, alternative_set_list_action, (Alternative* alt, ActionFn action), (alt, action))
VJ_GRAMMAR_WRAP(void, alternative_set_label, (Alternative* alt, const char* label), (alt, label))
RuleElement* element_token(Arena* arena, VJGrammarTokenType type) {
    return vj::parser::element_token_impl(
        arena, static_cast<GrammarTokenKind>(static_cast<int>(type)));
}
RuleElement* element_token_text(Arena* arena, VJGrammarTokenType type, const char* text) {
    return vj::parser::element_token_text_impl(
        arena, static_cast<GrammarTokenKind>(static_cast<int>(type)), text);
}
RuleElement* element_token(Arena* arena, GrammarTokenKind type) {
    return vj::parser::element_token_impl(arena, type);
}
RuleElement* element_token_text(Arena* arena, GrammarTokenKind type, const char* text) {
    return vj::parser::element_token_text_impl(arena, type, text);
}
VJ_GRAMMAR_WRAP(RuleElement*, element_rule_ref, (Arena* arena, int rule_id), (arena, rule_id))
VJ_GRAMMAR_WRAP(RuleElement*, element_rule, (Arena* arena, GrammarRule* rule), (arena, rule))
VJ_GRAMMAR_WRAP(RuleElement*, element_optional, (Arena* arena, RuleElement* sub), (arena, sub))
VJ_GRAMMAR_WRAP(RuleElement*, element_star, (Arena* arena, RuleElement* sub), (arena, sub))
VJ_GRAMMAR_WRAP(RuleElement*, element_plus, (Arena* arena, RuleElement* sub), (arena, sub))
VJ_GRAMMAR_WRAP(RuleElement*, element_sequence, (Arena* arena, int count, RuleElement** elements), (arena, count, elements))
VJ_GRAMMAR_WRAP(RuleElement*, element_choice, (Arena* arena, int count, RuleElement** elements), (arena, count, elements))
VJ_GRAMMAR_WRAP(RuleElement*, element_sequence_va, (Arena* arena, ...), (arena))
VJ_GRAMMAR_WRAP(RuleElement*, element_choice_va, (Arena* arena, ...), (arena))
VJ_GRAMMAR_WRAP(bool, element_is_nullable, (RuleElement* element, Grammar* grammar), (element, grammar))
VJ_GRAMMAR_WRAP(void, element_compute_first, (RuleElement* element, Grammar* grammar, int* first_set, int* size), (element, grammar, first_set, size))
VJ_GRAMMAR_WRAP(bool, rule_is_left_recursive, (GrammarRule* rule, Grammar* grammar), (rule, grammar))
VJ_GRAMMAR_WRAP(void, grammar_compute_sets, (Grammar* grammar), (grammar))
int grammar_predict_unique_alternative(Grammar* grammar, int rule_id,
                                       VJGrammarTokenType token_type) {
    return vj::parser::grammar_predict_unique_alternative_impl(
        grammar, rule_id, static_cast<GrammarTokenKind>(static_cast<int>(token_type)));
}
int grammar_predict_unique_alternative(Grammar* grammar, int rule_id,
                                       GrammarTokenKind token_type) {
    return vj::parser::grammar_predict_unique_alternative_impl(grammar, rule_id, token_type);
}
VJ_GRAMMAR_WRAP(bool, grammar_validate, (Grammar* grammar), (grammar))
VJ_GRAMMAR_WRAP(bool, grammar_validate_strict, (Grammar* grammar), (grammar))
VJ_GRAMMAR_WRAP(bool, grammar_analyze_graph, (Grammar* grammar, int root_rule_id, GrammarGraphReport* report), (grammar, root_rule_id, report))
VJ_GRAMMAR_WRAP(bool, grammar_validate_reachability, (Grammar* grammar, int root_rule_id), (grammar, root_rule_id))
VJ_GRAMMAR_WRAP(const char*, grammar_get_validation_errors, (void), ())
VJ_GRAMMAR_WRAP(void, element_print, (RuleElement* element), (element))
VJ_GRAMMAR_WRAP(void, alternative_print, (Alternative* alt), (alt))
VJ_GRAMMAR_WRAP(void, rule_print, (GrammarRule* rule), (rule))
VJ_GRAMMAR_WRAP(void, grammar_print, (Grammar* grammar), (grammar))

#undef VJ_GRAMMAR_WRAP
