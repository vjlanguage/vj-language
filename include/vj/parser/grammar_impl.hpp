#pragma once

#include "vj/grammar.hpp"

namespace vj::parser {

Grammar* grammar_create_impl(Arena* arena);
int grammar_capacity_impl(const Grammar* grammar);
Arena* grammar_arena_impl(const Grammar* grammar);
int grammar_rule_count_impl(const Grammar* grammar);
const char* grammar_rule_name_impl(const GrammarRule* rule);
int grammar_rule_id_impl(const GrammarRule* rule);
int grammar_rule_alternative_count_impl(const GrammarRule* rule);
Alternative** grammar_rule_alternatives_impl(GrammarRule* rule);
const Alternative* const* grammar_rule_alternatives_impl(const GrammarRule* rule);
RuleDirectActionFn grammar_rule_direct_action_impl(const GrammarRule* rule);
int alternative_element_count_impl(const Alternative* alt);
RuleElement** alternative_elements_impl(Alternative* alt);
const RuleElement* const* alternative_elements_impl(const Alternative* alt);
ActionFn alternative_action_impl(const Alternative* alt);
GrammarAlternativeOwnership alternative_ownership_impl(const Alternative* alt);
void alternative_clear_action_impl(Alternative* alt);
const char* alternative_label_impl(const Alternative* alt);
ElementType element_type_impl(const RuleElement* element);
GrammarTokenKind element_token_type_impl(const RuleElement* element);
const char* element_token_text_impl(const RuleElement* element);
int element_rule_id_impl(const RuleElement* element);
GrammarRule* element_rule_ptr_impl(const RuleElement* element);
RuleElement* element_sub_element_impl(const RuleElement* element);
RuleElement** element_sub_elements_impl(RuleElement* element);
const RuleElement* const* element_sub_elements_impl(const RuleElement* element);
int element_sub_count_impl(const RuleElement* element);
int grammar_add_rule_impl(Grammar* grammar, GrammarRule* rule);
GrammarRule* grammar_find_rule_impl(Grammar* grammar, const char* name);
GrammarRule* grammar_get_rule_impl(Grammar* grammar, int rule_id);
void grammar_destroy_impl(Grammar* grammar);
GrammarRule* rule_create_impl(Arena* arena, const char* name, int rule_id);
void rule_add_alternative_impl(GrammarRule* rule, Alternative* alt);
void rule_set_direct_action_impl(GrammarRule* rule, RuleDirectActionFn action);
GrammarRule* rule_new_impl(Arena* arena, const char* name, int alt_count, Alternative** alts);
Alternative* alternative_create_impl(Arena* arena);
void alternative_add_impl(Alternative* alt, RuleElement* element);
void alternative_set_action_impl(Alternative* alt, ActionFn action);
void alternative_set_list_action_impl(Alternative* alt, ActionFn action);
void alternative_set_label_impl(Alternative* alt, const char* label);
RuleElement* element_token_impl(Arena* arena, GrammarTokenKind type);
RuleElement* element_token_text_impl(Arena* arena, GrammarTokenKind type, const char* text);
RuleElement* element_rule_ref_impl(Arena* arena, int rule_id);
RuleElement* element_rule_impl(Arena* arena, GrammarRule* rule);
RuleElement* element_optional_impl(Arena* arena, RuleElement* sub);
RuleElement* element_star_impl(Arena* arena, RuleElement* sub);
RuleElement* element_plus_impl(Arena* arena, RuleElement* sub);
RuleElement* element_sequence_impl(Arena* arena, int count, RuleElement** elements);
RuleElement* element_choice_impl(Arena* arena, int count, RuleElement** elements);
RuleElement* element_sequence_va_impl(Arena* arena, ...);
RuleElement* element_choice_va_impl(Arena* arena, ...);
bool element_is_nullable_impl(RuleElement* element, Grammar* grammar);
void element_compute_first_impl(RuleElement* element, Grammar* grammar, int* first_set, int* size);
bool rule_is_left_recursive_impl(GrammarRule* rule, Grammar* grammar);
void grammar_compute_sets_impl(Grammar* grammar);
int grammar_predict_unique_alternative_impl(Grammar* grammar, int rule_id, GrammarTokenKind token_type);
bool grammar_validate_impl(Grammar* grammar);
bool grammar_validate_strict_impl(Grammar* grammar);
bool grammar_analyze_graph_impl(Grammar* grammar, int root_rule_id, GrammarGraphReport* report);
bool grammar_validate_reachability_impl(Grammar* grammar, int root_rule_id);
const char* grammar_get_validation_errors_impl(void);
void element_print_impl(RuleElement* element);
void alternative_print_impl(Alternative* alt);
void rule_print_impl(GrammarRule* rule);
void grammar_print_impl(Grammar* grammar);

}  // namespace vj::parser
