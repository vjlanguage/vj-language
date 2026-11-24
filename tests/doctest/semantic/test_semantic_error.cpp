/**
 * @file test_semantic_error.cpp
 * @brief Unit tests for semantic error recovery system
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include <doctest/doctest.h>

#include "vj/token.hpp"
#include "vj/type.hpp"
using enum TypeKind;
#include "vj/semantic_error.hpp"
#include "vj/arena.hpp"


#include <cstdio>
#include <cstring>

TEST_CASE("collector_init") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    CHECK(semantic_error_collector_init(&collector, &arena));
    
    CHECK(!semantic_error_has_errors(&collector));
    CHECK(!semantic_error_has_warnings(&collector));
    CHECK((semantic_error_count(&collector)) == (0));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

TEST_CASE("collector_init_null") {
    Arena arena;
    arena_init(&arena, 4096);
    
    CHECK(!semantic_error_collector_init(nullptr, &arena));
    
    SemanticErrorCollector collector;
    CHECK(!semantic_error_collector_init(&collector, nullptr));
    
    arena_destroy_contents(&arena);
}

TEST_CASE("collector_reset") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    
    // Add some errors
    Location const loc = {1, 1, 0};
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_TYPE_MISMATCH, loc, "Test error");
    CHECK((semantic_error_count(&collector)) == (1));
    
    // Reset
    semantic_error_collector_reset(&collector);
    CHECK((semantic_error_count(&collector)) == (0));
    CHECK(!semantic_error_has_errors(&collector));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Error Adding Tests
// ============================================================================

TEST_CASE("add_error") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {10, 5, 100};
    SemanticError const* err =
        semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR, SEM_ERR_TYPE_MISMATCH, loc,
                           "Type mismatch in expression");

    REQUIRE(err);
    CHECK((err->severity) == (SEMANTIC_SEVERITY_ERROR));
    CHECK((err->code) == (SEM_ERR_TYPE_MISMATCH));
    CHECK((err->location.line) == (10));
    CHECK((err->location.column) == (5));
    CHECK((err->message) == ("Type mismatch in expression"));
    
    CHECK(semantic_error_has_errors(&collector));
    CHECK((semantic_error_count(&collector)) == (1));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

TEST_CASE("add_warning") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {5, 10, 50};
    semantic_error_add(&collector, SEMANTIC_SEVERITY_WARNING,
                       SEM_WARN_UNUSED_VAR, loc, "Unused variable 'x'");
    
    CHECK(!semantic_error_has_errors(&collector));
    CHECK(semantic_error_has_warnings(&collector));
    CHECK((collector.warning_count) == (1));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

TEST_CASE("add_multiple_errors") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc1 = {1, 1, 0};
    Location const loc2 = {2, 1, 10};
    Location const loc3 = {3, 1, 20};

    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_TYPE_MISMATCH, loc1, "Error 1");
    semantic_error_add(&collector, SEMANTIC_SEVERITY_WARNING,
                       SEM_WARN_UNUSED_VAR, loc2, "Warning 1");
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_NAME_UNDEFINED, loc3, "Error 2");
    
    CHECK((semantic_error_count(&collector)) == (3));
    CHECK((collector.error_count_by_severity) == (2));
    CHECK((collector.warning_count) == (1));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

TEST_CASE("add_type_error") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    Location const loc = {5, 10, 50};
    SemanticError const* err =
        semantic_error_add_type(&collector, SEM_ERR_TYPE_MISMATCH, loc, "Expected int, got string",
                                type_int(&type_ctx), type_string(&type_ctx));

    REQUIRE(err);
    REQUIRE(err->expected_type);
    REQUIRE(err->actual_type);
    CHECK((err->expected_type->kind) == (TYPE_INT));
    CHECK((err->actual_type->kind) == (TYPE_STRING));
    
    type_context_destroy(&type_ctx);
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

TEST_CASE("add_name_error") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {10, 5, 100};
    SemanticError const* err = semantic_error_add_name(&collector, SEM_ERR_NAME_UNDEFINED, loc,
                                                       "Undefined variable", "undefined_var", 13);

    REQUIRE(err);
    REQUIRE(err->identifier);
    CHECK((err->identifier_len) == (13));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Related Info Tests
// ============================================================================

TEST_CASE("add_related_info") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {10, 5, 100};
    Location const related_loc = {5, 5, 50};

    SemanticError* err = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                             SEM_ERR_NAME_REDEFINITION, loc,
                                             "Variable 'x' redefined");
    
    semantic_error_add_related(err, related_loc, "Previously defined here");
    
    CHECK((err->related_count) == (1));
    CHECK((err->related[0].location.line) == (5));
    CHECK((err->related[0].message) == ("Previously defined here"));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

TEST_CASE("add_multiple_related") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {20, 5, 200};
    SemanticError* err = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                             SEM_ERR_NAME_AMBIGUOUS, loc,
                                             "Ambiguous reference to 'foo'");

    Location const rel1 = {5, 1, 50};
    Location const rel2 = {10, 1, 100};
    Location const rel3 = {15, 1, 150};

    semantic_error_add_related(err, rel1, "Candidate 1");
    semantic_error_add_related(err, rel2, "Candidate 2");
    semantic_error_add_related(err, rel3, "Candidate 3");
    
    CHECK((err->related_count) == (3));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Fix Suggestion Tests
// ============================================================================

TEST_CASE("add_fix_suggestion") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {10, 5, 100};
    SemanticError* err = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                             SEM_ERR_NAME_UNDEFINED, loc,
                                             "Undefined variable 'count'");
    
    semantic_error_add_fix(err, FIX_RENAME,
                          "Did you mean 'counter'?",
                          loc, loc, "counter");
    
    CHECK((err->fix_count) == (1));
    CHECK((err->fixes[0].type) == (FIX_RENAME));
    CHECK((err->fixes[0].description) == ("Did you mean 'counter'?"));
    CHECK((err->fixes[0].replacement) == ("counter"));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

TEST_CASE("add_multiple_fixes") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {10, 5, 100};
    SemanticError* err = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                             SEM_ERR_TYPE_MISMATCH, loc,
                                             "Type mismatch");
    
    semantic_error_add_fix(err, FIX_CAST, "Add explicit cast", loc, loc, "(int)");
    semantic_error_add_fix(err, FIX_ADD_TYPE, "Add type annotation", loc, loc, ": int");
    
    CHECK((err->fix_count) == (2));
    CHECK((err->fixes[0].type) == (FIX_CAST));
    CHECK((err->fixes[1].type) == (FIX_ADD_TYPE));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Error Limit Tests
// ============================================================================

TEST_CASE("error_limit") {
    Arena arena;
    arena_init(&arena, 8192);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    semantic_error_set_limits(&collector, 5, 10);

    Location const loc = {1, 1, 0};

    // Add up to limit
    for (size_t i = 0; i < 5; i++) {
        SemanticError const* err = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                                      SEM_ERR_TYPE_MISMATCH, loc, "Error");
        REQUIRE(err);
    }
    
    CHECK_FALSE(collector.limit_reached);
    
    // This should fail (over limit)
    SemanticError const* err = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                                  SEM_ERR_TYPE_MISMATCH, loc, "Over limit");
    CHECK_FALSE(err);
    CHECK(collector.limit_reached);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

TEST_CASE("should_continue_recovery_none") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    semantic_error_set_recovery(&collector, RECOVERY_NONE);
    
    CHECK(semantic_error_should_continue(&collector));

    Location const loc = {1, 1, 0};
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_TYPE_MISMATCH, loc, "Error");
    
    CHECK_FALSE(semantic_error_should_continue(&collector));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

TEST_CASE("should_continue_recovery_full") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    semantic_error_set_recovery(&collector, RECOVERY_FULL);

    Location const loc = {1, 1, 0};
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_TYPE_MISMATCH, loc, "Error");
    
    CHECK(semantic_error_should_continue(&collector));
    
    // But fatal should still stop
    semantic_error_add(&collector, SEMANTIC_SEVERITY_FATAL,
                       SEM_ERR_NAME_CIRCULAR_REF, loc, "Fatal");
    
    CHECK_FALSE(semantic_error_should_continue(&collector));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Severity Level Tests
// ============================================================================

TEST_CASE("severity_levels") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {1, 1, 0};

    semantic_error_add(&collector, SEMANTIC_SEVERITY_HINT, SEM_HINT_PREFER_CONST, loc, "Hint");
    semantic_error_add(&collector, SEMANTIC_SEVERITY_INFO, SEM_WARN_UNUSED_VAR, loc, "Info");
    semantic_error_add(&collector, SEMANTIC_SEVERITY_WARNING, SEM_WARN_UNUSED_VAR, loc, "Warning");
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR, SEM_ERR_TYPE_MISMATCH, loc, "Error");
    
    CHECK((collector.hint_count) == (1));
    CHECK((collector.info_count) == (1));
    CHECK((collector.warning_count) == (1));
    CHECK((collector.error_count_by_severity) == (1));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Name Helper Tests
// ============================================================================

TEST_CASE("severity_names") {
    CHECK((semantic_severity_name(SEMANTIC_SEVERITY_HINT)) == ("hint"));
    CHECK((semantic_severity_name(SEMANTIC_SEVERITY_INFO)) == ("info"));
    CHECK((semantic_severity_name(SEMANTIC_SEVERITY_WARNING)) == ("warning"));
    CHECK((semantic_severity_name(SEMANTIC_SEVERITY_ERROR)) == ("error"));
    CHECK((semantic_severity_name(SEMANTIC_SEVERITY_FATAL)) == ("fatal"));
}

TEST_CASE("category_names") {
    CHECK((semantic_category_name(SEMANTIC_CAT_TYPE)) == ("type"));
    CHECK((semantic_category_name(SEMANTIC_CAT_NAME)) == ("name"));
    CHECK((semantic_category_name(SEMANTIC_CAT_SCOPE)) == ("scope"));
    CHECK((semantic_category_name(SEMANTIC_CAT_DECLARATION)) == ("declaration"));
}

TEST_CASE("error_code_names") {
    CHECK((semantic_error_code_name(SEM_ERR_TYPE_MISMATCH)) == ("type_mismatch"));
    CHECK((semantic_error_code_name(SEM_ERR_NAME_UNDEFINED)) == ("undefined"));
    CHECK((semantic_error_code_name(SEM_ERR_SCOPE_BREAK_OUTSIDE)) == ("break_outside_loop"));
    CHECK((semantic_error_code_name(SEM_WARN_UNUSED_VAR)) == ("unused_variable"));
}

TEST_CASE("fix_type_names") {
    CHECK((semantic_fix_type_name(FIX_NONE)) == ("none"));
    CHECK((semantic_fix_type_name(FIX_REPLACE)) == ("replace"));
    CHECK((semantic_fix_type_name(FIX_RENAME)) == ("rename"));
    CHECK((semantic_fix_type_name(FIX_CAST)) == ("cast"));
}

// ============================================================================
// Error Category Tests
// ============================================================================

TEST_CASE("error_categories") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {1, 1, 0};

    // Type error
    SemanticError const* err1 =
        semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR, SEM_ERR_TYPE_MISMATCH, loc, "Type");
    CHECK((err1->category) == (SEMANTIC_CAT_TYPE));
    
    // Name error
    SemanticError const* err2 = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                                   SEM_ERR_NAME_UNDEFINED, loc, "Name");
    CHECK((err2->category) == (SEMANTIC_CAT_NAME));
    
    // Scope error
    SemanticError const* err3 = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                                   SEM_ERR_SCOPE_BREAK_OUTSIDE, loc, "Scope");
    CHECK((err3->category) == (SEMANTIC_CAT_SCOPE));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Source Context Tests
// ============================================================================

TEST_CASE("source_context") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    
    const char* source = "let x = 10\nlet y = x + foo\n";
    semantic_error_set_source(&collector, "test.vj", source);

    Location const loc = {2, 13, 24};  // Position of 'foo'
    SemanticError const* err =
        semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR, SEM_ERR_NAME_UNDEFINED, loc,
                           "Undefined identifier 'foo'");

    REQUIRE(err->source_line);
    // Source line should be "let y = x + foo"
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Error Format Tests
// ============================================================================

TEST_CASE("error_format") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    Location const loc = {10, 5, 100};
    SemanticError const* err =
        semantic_error_add_type(&collector, SEM_ERR_TYPE_MISMATCH, loc, "Type mismatch",
                                type_int(&type_ctx), type_string(&type_ctx));

    char buffer[512];
    size_t const len = semantic_error_format(err, buffer, sizeof(buffer), "test.vj", nullptr);

    CHECK(len > 0);
    CHECK(strstr(buffer, "test.vj") != nullptr);
    CHECK(strstr(buffer, "10:5") != nullptr);
    CHECK(strstr(buffer, "Type mismatch") != nullptr);
    
    type_context_destroy(&type_ctx);
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Error Get Tests
// ============================================================================

TEST_CASE("get_error") {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc1 = {1, 1, 0};
    Location const loc2 = {2, 1, 10};

    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_TYPE_MISMATCH, loc1, "First");
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_NAME_UNDEFINED, loc2, "Second");
    
    const SemanticError* err0 = semantic_error_get(&collector, 0);
    const SemanticError* err1 = semantic_error_get(&collector, 1);
    const SemanticError* err2 = semantic_error_get(&collector, 2);  // Out of bounds
    
    REQUIRE(err0);
    REQUIRE(err1);
    CHECK_FALSE(err2);
    
    CHECK((err0->code) == (SEM_ERR_TYPE_MISMATCH));
    CHECK((err1->code) == (SEM_ERR_NAME_UNDEFINED));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
}

