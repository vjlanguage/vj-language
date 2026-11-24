/**
 * @file test_grammar.cpp
 * @brief Tests for grammar representation API
 */

#include "doctest/doctest.h"
#include <cstdio>
#include "vj/grammar.hpp"
#include "vj/parser/grammar_impl.hpp"
#include "vj/arena.hpp"
#include "vj/token.hpp"


#include <cstring>
#include <type_traits>

static_assert(std::is_enum_v<ElementType>);
static_assert(!std::is_convertible_v<ElementType, int>);
static_assert(std::is_enum_v<GrammarAlternativeOwnership>);
static_assert(!std::is_convertible_v<GrammarAlternativeOwnership, int>);
static_assert(std::is_trivially_copyable_v<ActionFn>);
static_assert(std::is_trivially_copyable_v<RuleDirectActionFn>);

// ============================================================================
// Helper Functions
// ============================================================================

static ASTNode* dummy_action(LLStarParser* parser, ASTNode** elements, int count) {
    (void)parser; (void)elements; (void)count;
    return nullptr;
}

static ASTNode* dummy_direct_action(LLStarParser* parser) {
    (void)parser;
    return nullptr;
}

// ============================================================================
// Grammar Construction Tests
// ============================================================================

TEST_CASE("test_grammar_create") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    Grammar const* grammar = grammar_create(arena);
    REQUIRE_MESSAGE(grammar != nullptr, "Grammar should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_count_impl(grammar) == 0,
                    "Initial rule count should be 0");
    REQUIRE_MESSAGE(vj::parser::grammar_capacity_impl(grammar) > 0,
                    "Grammar capacity should be greater than 0");
    REQUIRE_MESSAGE(vj::parser::grammar_arena_impl(grammar) == arena,
                    "Grammar arena should match the provided arena");

    arena_destroy(arena);
}

TEST_CASE("test_rule_create") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    GrammarRule const* rule = rule_create(arena, "test_rule", 42);
    REQUIRE_MESSAGE(rule != nullptr, "Rule should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(vj::parser::grammar_rule_name_impl(rule), "test_rule") == 0,
                    "Rule name should be 'test_rule'");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_id_impl(rule) == 42, "Rule ID should be 42");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternative_count_impl(rule) == 0,
                    "Initial alternative count should be 0");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternatives_impl(rule) != nullptr,
                    "Rule alternatives array should not be nullptr");

    arena_destroy(arena);
}

TEST_CASE("test_alternative_create") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    Alternative const* alt = alternative_create(arena);
    REQUIRE_MESSAGE(alt != nullptr, "Alternative should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::alternative_element_count_impl(alt) == 0,
                    "Initial element count should be 0");
    REQUIRE_MESSAGE(vj::parser::alternative_elements_impl(alt) != nullptr,
                    "Alternative elements array should not be nullptr");
    REQUIRE_MESSAGE(!vj::parser::alternative_action_impl(alt), "Initial action should be nullptr");
    REQUIRE_MESSAGE(vj::parser::alternative_label_impl(alt) == nullptr,
                    "Initial label should be nullptr");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_add_rule") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* rule1 = rule_create(arena, "rule1", 0);
    GrammarRule* rule2 = rule_create(arena, "rule2", 1);

    int const id1 = grammar_add_rule(grammar, rule1);
    int const id2 = grammar_add_rule(grammar, rule2);

    REQUIRE_MESSAGE(id1 >= 0, "First rule ID should be valid");
    REQUIRE_MESSAGE(id2 >= 0, "Second rule ID should be valid");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_count_impl(grammar) == 2,
                    "Grammar should have 2 rules");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_id_impl(rule1) >= 0, "Rule1 ID should be valid");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_id_impl(rule2) >= 0, "Rule2 ID should be valid");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_add_rule_assigns_automatic_ids_and_rejects_duplicates") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* automatic = rule_create(arena, "automatic", -1);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, automatic) == 0,
                    "Negative rule IDs should receive the next available ID");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_id_impl(automatic) == 0,
                    "Assigned rule ID should be stored on the rule");

    GrammarRule* duplicate = rule_create(arena, "duplicate", 0);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, duplicate) == -1,
                    "Adding a duplicate rule ID should fail instead of overwriting");
    REQUIRE_MESSAGE(grammar_get_rule(grammar, 0) == automatic,
                    "Duplicate insertion must preserve the original rule");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_find_rule") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* rule = rule_create(arena, "my_rule", 0);
    int const rule_id = grammar_add_rule(grammar, rule);
    REQUIRE_MESSAGE(rule_id >= 0, "Rule should be added successfully");

    GrammarRule const* found = grammar_find_rule(grammar, "my_rule");
    REQUIRE_MESSAGE(found != nullptr, "Found rule should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(vj::parser::grammar_rule_name_impl(found), vj::parser::grammar_rule_name_impl(rule)) == 0,
                    "Found rule should have same name");

    GrammarRule const* not_found = grammar_find_rule(grammar, "nonexistent");
    REQUIRE_MESSAGE(not_found == nullptr, "Nonexistent rule should return nullptr");

    arena_destroy(arena);
}

// ============================================================================
// Element Construction Tests
// ============================================================================

TEST_CASE("test_element_token") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    RuleElement const* elem = element_token(arena, TOKEN_KW_IF);
    REQUIRE_MESSAGE(elem != nullptr, "Token element should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(elem) == ElementType::TOKEN,
                    "Element type should be ElementType::TOKEN");
    REQUIRE_MESSAGE(vj::parser::element_token_type_impl(elem) == vj::lexer::TokenType::KW_IF,
                    "Token type should be TOKEN_KW_IF");
    REQUIRE_MESSAGE(vj::parser::element_token_text_impl(elem) == nullptr,
                    "Token text should be nullptr for token type elements");

    arena_destroy(arena);
}

TEST_CASE("test_element_token_text") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    RuleElement const* elem = element_token_text(arena, TOKEN_IDENTIFIER, "for");
    REQUIRE_MESSAGE(elem != nullptr, "Token text element should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(elem) == ElementType::TOKEN,
                    "Element type should be ElementType::TOKEN");
    REQUIRE_MESSAGE(vj::parser::element_token_type_impl(elem) == vj::lexer::TokenType::IDENTIFIER,
                    "Token type should be TOKEN_IDENTIFIER");
    REQUIRE_MESSAGE(std::strcmp(vj::parser::element_token_text_impl(elem), "for") == 0,
                    "Token text should be 'for'");

    arena_destroy(arena);
}

TEST_CASE("test_element_rule_ref") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    RuleElement const* elem = element_rule_ref(arena, 42);
    REQUIRE_MESSAGE(elem != nullptr, "Rule reference element should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(elem) == ElementType::RULE_REF,
                    "Element type should be ElementType::RULE_REF");
    REQUIRE_MESSAGE(vj::parser::element_rule_id_impl(elem) == 42, "Rule ID should be 42");

    arena_destroy(arena);
}

TEST_CASE("test_element_optional") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    RuleElement* sub = element_token(arena, TOKEN_KW_ELSE);
    RuleElement const* elem = element_optional(arena, sub);

    REQUIRE_MESSAGE(elem != nullptr, "Optional element should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(elem) == ElementType::OPTIONAL,
                    "Element type should be ElementType::OPTIONAL");
    REQUIRE_MESSAGE(vj::parser::element_sub_element_impl(elem) == sub,
                    "Sub-element should match the provided element");

    arena_destroy(arena);
}

TEST_CASE("test_element_star") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    RuleElement* sub = element_rule_ref(arena, 1);
    RuleElement const* elem = element_star(arena, sub);

    REQUIRE_MESSAGE(elem != nullptr, "Star element should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(elem) == ElementType::STAR,
                    "Element type should be ElementType::STAR");
    REQUIRE_MESSAGE(vj::parser::element_sub_element_impl(elem) == sub,
                    "Sub-element should match the provided element");

    arena_destroy(arena);
}

TEST_CASE("test_element_plus") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    RuleElement* sub = element_rule_ref(arena, 2);
    RuleElement const* elem = element_plus(arena, sub);

    REQUIRE_MESSAGE(elem != nullptr, "Plus element should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(elem) == ElementType::PLUS,
                    "Element type should be ElementType::PLUS");
    REQUIRE_MESSAGE(vj::parser::element_sub_element_impl(elem) == sub,
                    "Sub-element should match the provided element");

    arena_destroy(arena);
}

TEST_CASE("test_element_sequence") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    RuleElement* elem1 = element_token(arena, TOKEN_KW_IF);
    RuleElement* elem2 = element_rule_ref(arena, 5);
    RuleElement* elem3 = element_token(arena, TOKEN_LBRACE);

    RuleElement* elems[] = {elem1, elem2, elem3};
    RuleElement const* seq = element_sequence(arena, 3, elems);

    REQUIRE_MESSAGE(seq != nullptr, "Sequence element should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(seq) == ElementType::SEQUENCE,
                    "Element type should be ElementType::SEQUENCE");
    REQUIRE_MESSAGE(vj::parser::element_sub_count_impl(seq) == 3,
                    "Sequence should have 3 sub-elements");
    const RuleElement* const* seq_elements = vj::parser::element_sub_elements_impl(seq);
    REQUIRE_MESSAGE(seq_elements[0] == elem1, "First sub-element should match elem1");
    REQUIRE_MESSAGE(seq_elements[1] == elem2, "Second sub-element should match elem2");
    REQUIRE_MESSAGE(seq_elements[2] == elem3, "Third sub-element should match elem3");

    arena_destroy(arena);
}

TEST_CASE("test_element_choice") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    RuleElement* elem1 = element_token(arena, TOKEN_KW_IF);
    RuleElement* elem2 = element_token(arena, TOKEN_KW_WHILE);

    RuleElement* elems[] = {elem1, elem2};
    RuleElement const* choice = element_choice(arena, 2, elems);

    REQUIRE_MESSAGE(choice != nullptr, "Choice element should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(choice) == ElementType::CHOICE,
                    "Element type should be ElementType::CHOICE");
    REQUIRE_MESSAGE(vj::parser::element_sub_count_impl(choice) == 2,
                    "Choice should have 2 sub-elements");
    const RuleElement* const* choice_elements =
        vj::parser::element_sub_elements_impl(choice);
    REQUIRE_MESSAGE(choice_elements[0] == elem1, "First sub-element should match elem1");
    REQUIRE_MESSAGE(choice_elements[1] == elem2, "Second sub-element should match elem2");

    arena_destroy(arena);
}

// ============================================================================
// Alternative Tests
// ============================================================================

TEST_CASE("test_alternative_add_elements") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_IF));
    alternative_add(alt, element_rule_ref(arena, 1));
    alternative_add(alt, element_token(arena, TOKEN_LBRACE));

    REQUIRE_MESSAGE(vj::parser::alternative_element_count_impl(alt) == 3,
                    "Alternative should have 3 elements");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(vj::parser::alternative_elements_impl(alt)[0]) == ElementType::TOKEN,
                    "First element should be a token");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(vj::parser::alternative_elements_impl(alt)[1]) == ElementType::RULE_REF,
                    "Second element should be a rule reference");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(vj::parser::alternative_elements_impl(alt)[2]) == ElementType::TOKEN,
                    "Third element should be a token");

    arena_destroy(arena);
}

TEST_CASE("test_alternative_set_action") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    Alternative* alt = alternative_create(arena);
    alternative_set_action(alt, dummy_action);

    REQUIRE_MESSAGE(vj::parser::alternative_action_impl(alt).matches(dummy_action),
                    "Alternative action should match the provided action");

    arena_destroy(arena);
}

TEST_CASE("test_alternative_set_label") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    Alternative* alt = alternative_create(arena);
    alternative_set_label(alt, "test_label");

    REQUIRE_MESSAGE(std::strcmp(vj::parser::alternative_label_impl(alt), "test_label") == 0,
                    "Alternative label should be 'test_label'");

    arena_destroy(arena);
}

// ============================================================================
// Rule Tests
// ============================================================================

TEST_CASE("test_rule_add_alternative") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    GrammarRule* rule = rule_create(arena, "test", 0);

    Alternative* alt1 = alternative_create(arena);
    Alternative* alt2 = alternative_create(arena);

    rule_add_alternative(rule, alt1);
    rule_add_alternative(rule, alt2);

    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternative_count_impl(rule) == 2,
                    "Rule should have 2 alternatives");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternatives_impl(rule)[0] == alt1,
                    "First alternative should match alt1");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternatives_impl(rule)[1] == alt2,
                    "Second alternative should match alt2");

    arena_destroy(arena);
}

TEST_CASE("test_rule_new") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    Alternative* alt1 = alternative_create(arena);
    Alternative* alt2 = alternative_create(arena);
    Alternative* alts[] = {alt1, alt2};

    GrammarRule const* rule = rule_new(arena, "my_rule", 2, alts);

    REQUIRE_MESSAGE(rule != nullptr, "Rule should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(vj::parser::grammar_rule_name_impl(rule), "my_rule") == 0,
                    "Rule name should be 'my_rule'");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternative_count_impl(rule) == 2,
                    "Rule should have 2 alternatives");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternatives_impl(rule)[0] == alt1,
                    "First alternative should match alt1");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternatives_impl(rule)[1] == alt2,
                    "Second alternative should match alt2");

    arena_destroy(arena);
}

// ============================================================================
// Analysis Tests
// ============================================================================

TEST_CASE("test_element_is_nullable_token") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    RuleElement* elem = element_token(arena, TOKEN_KW_IF);
    REQUIRE_MESSAGE(!element_is_nullable(elem, grammar), "Token element should not be nullable");

    arena_destroy(arena);
}

TEST_CASE("test_element_is_nullable_optional") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    RuleElement* sub = element_token(arena, TOKEN_KW_ELSE);
    RuleElement* elem = element_optional(arena, sub);

    REQUIRE_MESSAGE(element_is_nullable(elem, grammar), "Optional element should be nullable");

    arena_destroy(arena);
}

TEST_CASE("test_element_is_nullable_star") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    RuleElement* sub = element_rule_ref(arena, 1);
    RuleElement* elem = element_star(arena, sub);

    REQUIRE_MESSAGE(element_is_nullable(elem, grammar), "Star element should be nullable");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_validate_valid") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    // rule1 : TOKEN_IF rule2
    Alternative* alt1 = alternative_create(arena);
    alternative_add(alt1, element_token(arena, TOKEN_KW_IF));
    alternative_add(alt1, element_rule_ref(arena, 1));
    GrammarRule* rule1 = rule_create(arena, "rule1", -1);
    rule_add_alternative(rule1, alt1);

    // rule2 : TOKEN_IDENTIFIER
    Alternative* alt2 = alternative_create(arena);
    alternative_add(alt2, element_token(arena, TOKEN_IDENTIFIER));
    GrammarRule* rule2 = rule_create(arena, "rule2", -1);
    rule_add_alternative(rule2, alt2);

    grammar_add_rule(grammar, rule1);
    grammar_add_rule(grammar, rule2);

    REQUIRE_MESSAGE(grammar_validate(grammar), "Grammar should be valid");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_graph_reports_complete_reachable_graph") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* root = rule_create(arena, "root", 0);
    Alternative* root_alt = alternative_create(arena);
    alternative_add(root_alt, element_rule_ref(arena, 1));
    rule_add_alternative(root, root_alt);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, root) == 0, "Root rule should be registered");

    GrammarRule* child = rule_create(arena, "child", 1);
    Alternative* child_alt = alternative_create(arena);
    alternative_add(child_alt, element_token(arena, TOKEN_IDENTIFIER));
    rule_add_alternative(child, child_alt);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, child) == 1, "Child rule should be registered");

    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Graph analysis should succeed");
    REQUIRE_MESSAGE(report.is_complete, "Fully reachable graph should be complete");
    REQUIRE_MESSAGE(report.registered_rule_count == 2, "Both rules should be registered");
    REQUIRE_MESSAGE(report.reachable_rule_count == 2, "Both rules should be reachable");
    REQUIRE_MESSAGE(report.unreachable_rule_count == 0, "No rule should be unreachable");
    REQUIRE_MESSAGE(grammar_validate_reachability(grammar, 0),
                    "Reachability validation should accept a complete graph");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_graph_rejects_orphan_rule") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    for (int rule_id = 0; rule_id < 2; ++rule_id) {
        GrammarRule* rule = rule_create(arena, rule_id == 0 ? "root" : "orphan", rule_id);
        Alternative* alt = alternative_create(arena);
        alternative_add(alt, element_token(arena, TOKEN_IDENTIFIER));
        rule_add_alternative(rule, alt);
        REQUIRE_MESSAGE(grammar_add_rule(grammar, rule) == rule_id, "Rule should be registered");
    }

    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Graph analysis should succeed");
    REQUIRE_MESSAGE(!report.is_complete, "Graph with an orphan should be incomplete");
    REQUIRE_MESSAGE(report.unreachable_rule_count == 1, "One orphan should be reported");
    REQUIRE_MESSAGE(report.first_unreachable_rule_id == 1, "Orphan rule ID should be reported");
    REQUIRE_MESSAGE(!grammar_validate_reachability(grammar, 0),
                    "Reachability validation should reject an orphan");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_graph_rejects_bad_reference_and_empty_productions") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* root = rule_create(arena, "root", 0);
    Alternative* bad_reference = alternative_create(arena);
    alternative_add(bad_reference, element_rule_ref(arena, 42));
    rule_add_alternative(root, bad_reference);
    Alternative* empty_alternative = alternative_create(arena);
    rule_add_alternative(root, empty_alternative);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, root) == 0, "Root rule should be registered");

    GrammarRule* empty_rule = rule_create(arena, "empty", 1);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, empty_rule) == 1, "Empty rule should be registered");

    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Graph analysis should succeed");
    REQUIRE_MESSAGE(!report.is_complete, "Malformed graph should be incomplete");
    REQUIRE_MESSAGE(report.invalid_reference_count == 1, "Bad reference should be reported");
    REQUIRE_MESSAGE(report.first_invalid_reference_rule_id == 42,
                    "Bad reference target should be retained");
    REQUIRE_MESSAGE(report.empty_alternative_count == 1, "Empty alternative should be reported");
    REQUIRE_MESSAGE(report.first_empty_alternative_rule_id == 0,
                    "Owning rule for empty alternative should be reported");
    REQUIRE_MESSAGE(report.unreachable_rule_count == 1,
                    "Unreferenced empty rule should also be reported as unreachable");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_graph_reports_legal_recursive_cycle") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* recursive = rule_create(arena, "recursive", 0);
    Alternative* terminal = alternative_create(arena);
    alternative_add(terminal, element_token(arena, TOKEN_IDENTIFIER));
    rule_add_alternative(recursive, terminal);
    Alternative* recurse = alternative_create(arena);
    alternative_add(recurse, element_token(arena, TOKEN_LPAREN));
    alternative_add(recurse, element_rule_ref(arena, 0));
    alternative_add(recurse, element_token(arena, TOKEN_RPAREN));
    rule_add_alternative(recursive, recurse);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, recursive) == 0, "Recursive rule should be registered");

    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Graph analysis should succeed");
    REQUIRE_MESSAGE(report.is_complete, "Reachable recursive grammar should remain complete");
    REQUIRE_MESSAGE(report.recursive_cycle_count > 0, "Recursive edge should be reported");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_graph_accepts_labeled_epsilon_only") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* root = rule_create(arena, "optional_root", 0);
    Alternative* terminal = alternative_create(arena);
    alternative_add(terminal, element_token(arena, TOKEN_IDENTIFIER));
    rule_add_alternative(root, terminal);
    Alternative* epsilon = alternative_create(arena);
    alternative_set_label(epsilon, "epsilon");
    rule_add_alternative(root, epsilon);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, root) == 0, "Optional root should be registered");

    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Graph analysis should succeed");
    REQUIRE_MESSAGE(report.is_complete, "Explicitly labeled epsilon should be valid");
    REQUIRE_MESSAGE(report.epsilon_alternative_count == 1, "Epsilon production should be reported");
    REQUIRE_MESSAGE(report.empty_alternative_count == 0,
                    "Intentional epsilon must not be reported as an accidental empty production");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_graph_rejects_multi_child_passthrough") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* root = rule_create(arena, "root", 0);
    Alternative* root_alt = alternative_create(arena);
    alternative_add(root_alt, element_rule_ref(arena, 1));
    alternative_add(root_alt, element_rule_ref(arena, 2));
    rule_add_alternative(root, root_alt);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, root) == 0, "Root should be registered");
    for (int rule_id = 1; rule_id <= 2; ++rule_id) {
        GrammarRule* child = rule_create(arena, rule_id == 1 ? "left" : "right", rule_id);
        Alternative* child_alt = alternative_create(arena);
        alternative_add(child_alt, element_token(arena, TOKEN_IDENTIFIER));
        rule_add_alternative(child, child_alt);
        REQUIRE_MESSAGE(grammar_add_rule(grammar, child) == rule_id, "Child should be registered");
    }

    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Graph analysis should succeed");
    REQUIRE_MESSAGE(!report.is_complete, "Two semantic children require an owning action");
    REQUIRE_MESSAGE(report.unowned_alternative_count == 1, "Unowned alternative should be reported");
    REQUIRE_MESSAGE(report.first_unowned_rule_id == 0, "Owning rule should be reported");
    REQUIRE_MESSAGE(report.first_unowned_alternative_index == 0,
                    "Unowned alternative index should be reported");

    arena_destroy(arena);
}

static void assert_grammar_owner_actions(Grammar* grammar, Alternative* ast_alt,
                                          Alternative* list_alt) {
    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Graph analysis should succeed");
    REQUIRE_MESSAGE(report.is_complete, "Actions should own multi-child alternatives");
    REQUIRE_MESSAGE(report.ast_owner_alternative_count == 1, "AST owner should be counted");
    REQUIRE_MESSAGE(report.list_owner_alternative_count == 1, "List owner should be counted");
    vj::parser::alternative_clear_action_impl(ast_alt);
    vj::parser::alternative_clear_action_impl(list_alt);
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Mutated graph analysis should succeed");
    REQUIRE_MESSAGE(!report.is_complete, "Removing declared owner actions must fail the gate");
    REQUIRE_MESSAGE(report.unowned_alternative_count == 2,
                    "Both removed owner actions should be detected");
}

TEST_CASE("test_grammar_graph_detects_removed_ast_and_list_actions") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* ast_rule = rule_create(arena, "ast_owner", 0);
    Alternative* ast_alt = alternative_create(arena);
    alternative_add(ast_alt, element_rule_ref(arena, 1));
    alternative_add(ast_alt, element_rule_ref(arena, 1));
    alternative_set_action(ast_alt, dummy_action);
    rule_add_alternative(ast_rule, ast_alt);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, ast_rule) == 0, "AST rule should be registered");

    GrammarRule* list_rule = rule_create(arena, "list_owner", 1);
    Alternative* list_alt = alternative_create(arena);
    alternative_add(list_alt, element_token(arena, TOKEN_IDENTIFIER));
    alternative_set_list_action(list_alt, dummy_action);
    rule_add_alternative(list_rule, list_alt);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, list_rule) == 1, "List rule should be registered");

    // Keep the list rule reachable without making the root's AST shape depend on it.
    alternative_add(ast_alt, element_optional(arena, element_rule_ref(arena, 1)));

    assert_grammar_owner_actions(grammar, ast_alt, list_alt);

    arena_destroy(arena);
}

TEST_CASE("test_grammar_first_prediction_handles_nullable_ambiguity_and_reordering") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* identifier = rule_create(arena, "identifier", 1);
    Alternative* identifier_alt = alternative_create(arena);
    alternative_add(identifier_alt, element_token(arena, TOKEN_IDENTIFIER));
    rule_add_alternative(identifier, identifier_alt);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, identifier) == 1,
                    "Identifier child should be registered");

    GrammarRule* root = rule_create(arena, "root", 0);
    Alternative* nullable_prefix = alternative_create(arena);
    alternative_add(nullable_prefix,
                    element_optional(arena, element_token(arena, TOKEN_NEWLINE)));
    alternative_add(nullable_prefix, element_rule_ref(arena, 1));
    rule_add_alternative(root, nullable_prefix);
    Alternative* integer = alternative_create(arena);
    alternative_add(integer, element_token(arena, TOKEN_INTEGER));
    rule_add_alternative(root, integer);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, root) == 0, "Root should be registered");
    grammar_compute_sets(grammar);

    REQUIRE_MESSAGE(grammar_predict_unique_alternative(grammar, 0, TOKEN_IDENTIFIER) == 0,
                    "Nullable prefixes should expose the following identifier FIRST token");
    REQUIRE_MESSAGE(grammar_predict_unique_alternative(grammar, 0, TOKEN_NEWLINE) == 0,
                    "Optional prefix token should belong to the alternative FIRST set");
    REQUIRE_MESSAGE(grammar_predict_unique_alternative(grammar, 0, TOKEN_INTEGER) == 1,
                    "Distinct terminal should select its unique alternative");

    Alternative* ambiguous = alternative_create(arena);
    alternative_add(ambiguous, element_token(arena, TOKEN_IDENTIFIER));
    rule_add_alternative(root, ambiguous);
    REQUIRE_MESSAGE(grammar_predict_unique_alternative(grammar, 0, TOKEN_IDENTIFIER) == -1,
                    "Shared FIRST tokens must remain ambiguous");

    Alternative** root_alternatives = vj::parser::grammar_rule_alternatives_impl(root);
    Alternative* moved = root_alternatives[1];
    root_alternatives[1] = root_alternatives[2];
    root_alternatives[2] = moved;
    REQUIRE_MESSAGE(grammar_predict_unique_alternative(grammar, 0, TOKEN_INTEGER) == 2,
                    "Prediction should follow reordered grammar metadata");

    arena_destroy(arena);
}

TEST_CASE("test_grammar_graph_requires_executable_direct_owner") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Grammar* grammar = grammar_create(arena);

    GrammarRule* root = rule_create(arena, "direct_root", 0);
    Alternative* root_alt = alternative_create(arena);
    alternative_add(root_alt, element_rule_ref(arena, 1));
    alternative_add(root_alt, element_rule_ref(arena, 1));
    rule_add_alternative(root, root_alt);
    rule_set_direct_action(root, dummy_direct_action);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, root) == 0, "Direct root should be registered");

    GrammarRule* child = rule_create(arena, "child", 1);
    Alternative* child_alt = alternative_create(arena);
    alternative_add(child_alt, element_token(arena, TOKEN_IDENTIFIER));
    rule_add_alternative(child, child_alt);
    REQUIRE_MESSAGE(grammar_add_rule(grammar, child) == 1, "Child should be registered");

    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Graph analysis should succeed");
    REQUIRE_MESSAGE(report.is_complete, "Executable direct action should own all semantic children");
    REQUIRE_MESSAGE(report.ast_owner_alternative_count == 1,
                    "Direct action should be classified as an AST owner");

    rule_set_direct_action(root, nullptr);
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, 0, &report), "Mutated graph analysis should succeed");
    REQUIRE_MESSAGE(!report.is_complete, "Removing executable direct owner must fail the gate");
    REQUIRE_MESSAGE(report.unowned_alternative_count == 1,
                    "Removed direct owner should expose its unowned alternative");

    arena_destroy(arena);
}

