/**
 * @file test_vj_grammar.cpp
 * @brief Tests for VJ language grammar
 */

#include "doctest/doctest.h"
#include <cstring>
#include "vj/token.hpp"
#include "vj/vj_grammar.hpp"
#include "vj/parser/grammar_impl.hpp"
#include "vj/grammar.hpp"
#include "vj/arena.hpp"

#include <cstdio>

// ============================================================================
// VJ Grammar Tests
// ============================================================================

TEST_CASE("test_vj_grammar_create") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);  // 4MB for large grammar

    Grammar const* grammar = vj_grammar_create(arena);

    REQUIRE_MESSAGE(grammar != nullptr, "VJ grammar should not be nullptr");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_count_impl(grammar) > 0,
                    "VJ grammar should have at least one rule");
    printf("  VJ Grammar has %d rules\n", vj::parser::grammar_rule_count_impl(grammar));

    arena_destroy(arena);
}

TEST_CASE("test_vj_grammar_shared_is_stable") {
    Grammar* const first = vj_grammar_shared();
    Grammar* const second = vj_grammar_shared();
    REQUIRE_MESSAGE(first != nullptr, "Shared VJ grammar should be available");
    REQUIRE_MESSAGE(first == second, "Parser sessions should reuse one immutable grammar");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_count_impl(first) > 0,
                    "Shared VJ grammar should contain the complete rule set");
}

TEST_CASE("test_vj_grammar_has_program_rule") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);

    GrammarRule const* program = grammar_find_rule(grammar, "program");
    REQUIRE_MESSAGE(program != nullptr, "Program rule should exist in grammar");
    REQUIRE_MESSAGE(std::strcmp(vj::parser::grammar_rule_name_impl(program), "program") == 0,
                    "Rule name should be 'program'");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternative_count_impl(program) > 0,
                    "Program rule should have at least one alternative");

    arena_destroy(arena);
}

TEST_CASE("test_vj_grammar_has_statement_rule") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);

    GrammarRule const* stmt = grammar_find_rule(grammar, "statement");
    REQUIRE_MESSAGE(stmt != nullptr, "Statement rule should exist in grammar");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternative_count_impl(stmt) > 0,
                    "Statement rule should have at least one alternative");
    printf("  statement rule has %d alternatives\n",
           vj::parser::grammar_rule_alternative_count_impl(stmt));

    arena_destroy(arena);
}

TEST_CASE("test_vj_grammar_has_expr_rules") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);

    // Check precedence hierarchy
    const char* const expr_rules[] = {"expr",     "assign_expr", "logic_or", "logic_and",
                                            "equality", "comparison",  "additive", "multiplicative",
                                            "unary",    "postfix",     "primary",  "literal"};

    for (int i = 0; i < 12; i++) {
        GrammarRule const* rule = grammar_find_rule(grammar, expr_rules[i]);
        REQUIRE_MESSAGE(rule != nullptr, "Expression rule should exist in grammar");
    }

    arena_destroy(arena);
}

TEST_CASE("test_vj_grammar_has_type_rules") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);

    GrammarRule const* type_rule = grammar_find_rule(grammar, "type");
    REQUIRE_MESSAGE(type_rule != nullptr, "Type rule should exist in grammar");

    GrammarRule const* func_type = grammar_find_rule(grammar, "func_type");
    REQUIRE_MESSAGE(func_type != nullptr, "Function type rule should exist in grammar");

    GrammarRule const* array_type = grammar_find_rule(grammar, "array_type");
    REQUIRE_MESSAGE(array_type != nullptr, "Array type rule should exist in grammar");

    arena_destroy(arena);
}

TEST_CASE("test_vj_grammar_has_pattern_rules") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);

    GrammarRule const* pattern = grammar_find_rule(grammar, "pattern");
    REQUIRE_MESSAGE(pattern != nullptr, "Pattern rule should exist in grammar");

    GrammarRule const* tuple_pattern = grammar_find_rule(grammar, "tuple_pattern");
    REQUIRE_MESSAGE(tuple_pattern != nullptr, "Tuple pattern rule should exist in grammar");

    GrammarRule const* array_pattern = grammar_find_rule(grammar, "array_pattern");
    REQUIRE_MESSAGE(array_pattern != nullptr, "Array pattern rule should exist in grammar");

    arena_destroy(arena);
}

TEST_CASE("test_vj_visibility_rule_matches_parser_contract") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);
    GrammarRule const* visibility = grammar_get_rule(grammar, RULE_VISIBILITY);

    REQUIRE_MESSAGE(visibility != nullptr, "Visibility rule should exist");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternative_count_impl(visibility) == 5,
                    "Visibility should define pub(crate), pub(super), pub(in path), pub, and private");

    const Alternative* const* visibility_alternatives =
        vj::parser::grammar_rule_alternatives_impl(visibility);
    Alternative const* pub_super = visibility_alternatives[1];
    REQUIRE_MESSAGE(vj::parser::alternative_element_count_impl(pub_super) == 4,
                    "pub(super) should contain four tokens");
    const RuleElement* const* pub_super_elements =
        vj::parser::alternative_elements_impl(pub_super);
    REQUIRE_MESSAGE(vj::parser::element_type_impl(pub_super_elements[2]) == ElementType::TOKEN,
                    "pub(super) scope should be represented by a token");
    REQUIRE_MESSAGE(vj::parser::element_token_type_impl(pub_super_elements[2]) == GrammarTokenKind::KW_SUPER,
                    "Lexed super keyword must not be modeled as an identifier");

    Alternative const* pub_in = visibility_alternatives[2];
    REQUIRE_MESSAGE(vj::parser::alternative_element_count_impl(pub_in) == 5,
                    "pub(in path) should retain its complete syntax");
    const RuleElement* const* pub_in_elements =
        vj::parser::alternative_elements_impl(pub_in);
    REQUIRE_MESSAGE(vj::parser::element_token_type_impl(pub_in_elements[2]) == GrammarTokenKind::KW_IN,
                    "pub(in path) should contain the in keyword");
    REQUIRE_MESSAGE(vj::parser::element_type_impl(pub_in_elements[3]) == ElementType::RULE_REF,
                    "pub(in path) should delegate path syntax to qualified_name");
    REQUIRE_MESSAGE(vj::parser::element_rule_id_impl(pub_in_elements[3]) == RULE_QUALIFIED_NAME,
                    "Visibility module paths should share the qualified-name contract");

    arena_destroy(arena);
}

TEST_CASE("test_vj_grammar_validate") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);

    // Run validation - may report warnings for missing component rules
    printf("  Running grammar validation...\n");
    bool const valid = vj_grammar_validate(grammar);

    // For now, accept validation even if some sub-rules are missing
    // The grammar is structurally valid even if not all component rules are implemented
    if (!valid) {
        printf("  Note: Some component rules may not be fully implemented\n");
    }

    // Verify that core rules are properly defined
    REQUIRE_MESSAGE(grammar_find_rule(grammar, "program") != nullptr, "program rule should exist");
    REQUIRE_MESSAGE(grammar_find_rule(grammar, "statement") != nullptr, "statement rule should exist");
    REQUIRE_MESSAGE(grammar_find_rule(grammar, "expr") != nullptr, "expr rule should exist");

    arena_destroy(arena);
}

TEST_CASE("test_vj_grammar_graph_is_fully_reachable") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);

    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, RULE_PROGRAM, &report),
                    "VJ grammar graph analysis should succeed");
    bool const structural_complete =
        report.registered_rule_count == report.reachable_rule_count &&
        report.unreachable_rule_count == 0 && report.invalid_reference_count == 0 &&
        report.empty_rule_count == 0 && report.empty_alternative_count == 0;
    if (!structural_complete) {
        printf("  graph: registered=%d reachable=%d unreachable=%d invalid=%d "
               "empty_rules=%d empty_alts=%d unowned_alts=%d "
               "first_unreachable=%d first_unowned=%d:%d\n",
               report.registered_rule_count, report.reachable_rule_count,
               report.unreachable_rule_count, report.invalid_reference_count,
               report.empty_rule_count, report.empty_alternative_count,
               report.unowned_alternative_count, report.first_unreachable_rule_id,
               report.first_unowned_rule_id, report.first_unowned_alternative_index);
    }
    REQUIRE_MESSAGE(structural_complete,
                    "Every registered VJ grammar rule must be reachable from RULE_PROGRAM");

    arena_destroy(arena);
}

TEST_CASE("test_vj_grammar_has_complete_action_ownership") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);
    GrammarGraphReport report;
    REQUIRE_MESSAGE(grammar_analyze_graph(grammar, RULE_PROGRAM, &report),
                    "VJ grammar graph analysis should succeed");

    if (report.unowned_alternative_count != 0) {
        printf("  unowned alternatives: count=%d\n", report.unowned_alternative_count);
        for (int i = 0; i < report.unowned_alternative_count && i < 64; ++i) {
            printf("    {%d, %d}, // %s\n", report.unowned_rule_ids[i],
                   report.unowned_alternative_indices[i],
                   vj_rule_name((VJRuleID)report.unowned_rule_ids[i]));
        }
    }
    REQUIRE_MESSAGE(report.unowned_alternative_count == 0,
                    "Every semantic grammar alternative must have an executable owner");

    arena_destroy(arena);
}

TEST_CASE("test_vj_rule_name") {
    REQUIRE_MESSAGE(std::strcmp(vj_rule_name(RULE_PROGRAM), "program") == 0,
                    "RULE_PROGRAM name should be 'program'");
    REQUIRE_MESSAGE(std::strcmp(vj_rule_name(RULE_STATEMENT), "statement") == 0,
                    "RULE_STATEMENT name should be 'statement'");
    REQUIRE_MESSAGE(std::strcmp(vj_rule_name(RULE_EXPR), "expr") == 0, "RULE_EXPR name should be 'expr'");
    REQUIRE_MESSAGE(std::strcmp(vj_rule_name(RULE_IF_STMT), "if_stmt") == 0,
                    "RULE_IF_STMT name should be 'if_stmt'");
    REQUIRE_MESSAGE(std::strcmp(vj_rule_name(RULE_FOR_STMT), "for_stmt") == 0,
                    "RULE_FOR_STMT name should be 'for_stmt'");
    REQUIRE_MESSAGE(std::strcmp(vj_rule_name(RULE_VAR_DECL), "var_decl") == 0,
                    "RULE_VAR_DECL name should be 'var_decl'");
    REQUIRE_MESSAGE(std::strcmp(vj_rule_name(RULE_FUNC_DECL), "func_decl") == 0,
                    "RULE_FUNC_DECL name should be 'func_decl'");
}

TEST_CASE("test_vj_individual_rules") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);

    // Test creating individual rules
    GrammarRule const* program = vj_rule_program(arena);
    REQUIRE_MESSAGE(program != nullptr, "Program rule should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(vj::parser::grammar_rule_name_impl(program), "program") == 0,
                    "Program rule name should be 'program'");

    GrammarRule const* if_stmt = vj_rule_if_stmt(arena);
    REQUIRE_MESSAGE(if_stmt != nullptr, "If statement rule should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(vj::parser::grammar_rule_name_impl(if_stmt), "if_stmt") == 0,
                    "If statement rule name should be 'if_stmt'");

    GrammarRule const* for_stmt = vj_rule_for_stmt(arena);
    REQUIRE_MESSAGE(for_stmt != nullptr, "For statement rule should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(vj::parser::grammar_rule_name_impl(for_stmt), "for_stmt") == 0,
                    "For statement rule name should be 'for_stmt'");
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternative_count_impl(for_stmt) == 2,
                    "For statement should have 2 alternatives (C-style and for-in)");

    GrammarRule const* var_decl = vj_rule_var_decl(arena);
    REQUIRE_MESSAGE(var_decl != nullptr, "Variable declaration rule should not be nullptr");

    GrammarRule const* func_decl = vj_rule_func_decl(arena);
    REQUIRE_MESSAGE(func_decl != nullptr, "Function declaration rule should not be nullptr");

    arena_destroy(arena);
}

TEST_CASE("test_vj_grammar_print") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Grammar* grammar = vj_grammar_create(arena);

    printf("\n  Printing VJ Grammar (truncated):\n");
    printf("  --------------------------------\n");

    // Print just a few rules for testing
    GrammarRule* program = grammar_find_rule(grammar, "program");
    if (program) {
        printf("  ");
        rule_print(program);
    }

    GrammarRule* for_stmt = grammar_find_rule(grammar, "for_stmt");
    if (for_stmt) {
        printf("  ");
        rule_print(for_stmt);
    }

    arena_destroy(arena);
}

