/**
 * @file test_semantic_error.cpp
 * @brief Unit tests for semantic error recovery system
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/token.hpp"
#include "vj/type.hpp"
using enum TypeKind;
#include "vj/semantic_error.hpp"
#include "vj/arena.hpp"


#include <cstdio>
#include <cstring>


// ============================================================================
// Test Framework
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static bool test_##name(void)

#define RUN_TEST(name) do { \
    printf("  Testing %s... ", #name); \
    if (test_##name()) { \
        printf("PASSED\n"); \
        tests_passed++; \
    } else { \
        printf("FAILED\n"); \
        tests_failed++; \
    } \
} while (0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("\n    ASSERT FAILED: %s (line %d)\n", #cond, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("\n    ASSERT_EQ FAILED: %s != %s (line %d)\n", #a, #b, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_STREQ(a, b) ASSERT(strcmp((a), (b)) == 0)
#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) ASSERT(!(cond))
#define ASSERT_NOT_NULL(ptr) ASSERT((ptr) != nullptr)
#define ASSERT_NULL(ptr) ASSERT((ptr) == nullptr)

// ============================================================================
// Collector Initialization Tests
// ============================================================================

TEST(collector_init) {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    ASSERT_TRUE(semantic_error_collector_init(&collector, &arena));
    
    ASSERT_FALSE(semantic_error_has_errors(&collector));
    ASSERT_FALSE(semantic_error_has_warnings(&collector));
    ASSERT_EQ(semantic_error_count(&collector), 0);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

TEST(collector_init_null) {
    Arena arena;
    arena_init(&arena, 4096);
    
    ASSERT_FALSE(semantic_error_collector_init(nullptr, &arena));
    
    SemanticErrorCollector collector;
    ASSERT_FALSE(semantic_error_collector_init(&collector, nullptr));
    
    arena_destroy_contents(&arena);
    return true;
}

TEST(collector_reset) {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    
    // Add some errors
    Location const loc = {1, 1, 0};
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_TYPE_MISMATCH, loc, "Test error");
    ASSERT_EQ(semantic_error_count(&collector), 1);
    
    // Reset
    semantic_error_collector_reset(&collector);
    ASSERT_EQ(semantic_error_count(&collector), 0);
    ASSERT_FALSE(semantic_error_has_errors(&collector));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Error Adding Tests
// ============================================================================

TEST(add_error) {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {10, 5, 100};
    SemanticError const* err =
        semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR, SEM_ERR_TYPE_MISMATCH, loc,
                           "Type mismatch in expression");

    ASSERT_NOT_NULL(err);
    ASSERT_EQ(err->severity, SEMANTIC_SEVERITY_ERROR);
    ASSERT_EQ(err->code, SEM_ERR_TYPE_MISMATCH);
    ASSERT_EQ(err->location.line, 10);
    ASSERT_EQ(err->location.column, 5);
    ASSERT_STREQ(err->message, "Type mismatch in expression");
    
    ASSERT_TRUE(semantic_error_has_errors(&collector));
    ASSERT_EQ(semantic_error_count(&collector), 1);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

TEST(add_warning) {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {5, 10, 50};
    semantic_error_add(&collector, SEMANTIC_SEVERITY_WARNING,
                       SEM_WARN_UNUSED_VAR, loc, "Unused variable 'x'");
    
    ASSERT_FALSE(semantic_error_has_errors(&collector));
    ASSERT_TRUE(semantic_error_has_warnings(&collector));
    ASSERT_EQ(collector.warning_count, 1);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

TEST(add_multiple_errors) {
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
    
    ASSERT_EQ(semantic_error_count(&collector), 3);
    ASSERT_EQ(collector.error_count_by_severity, 2);
    ASSERT_EQ(collector.warning_count, 1);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

TEST(add_type_error) {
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

    ASSERT_NOT_NULL(err);
    ASSERT_NOT_NULL(err->expected_type);
    ASSERT_NOT_NULL(err->actual_type);
    ASSERT_EQ(err->expected_type->kind, TYPE_INT);
    ASSERT_EQ(err->actual_type->kind, TYPE_STRING);
    
    type_context_destroy(&type_ctx);
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

TEST(add_name_error) {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {10, 5, 100};
    SemanticError const* err = semantic_error_add_name(&collector, SEM_ERR_NAME_UNDEFINED, loc,
                                                       "Undefined variable", "undefined_var", 13);

    ASSERT_NOT_NULL(err);
    ASSERT_NOT_NULL(err->identifier);
    ASSERT_EQ(err->identifier_len, 13);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Related Info Tests
// ============================================================================

TEST(add_related_info) {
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
    
    ASSERT_EQ(err->related_count, 1);
    ASSERT_EQ(err->related[0].location.line, 5);
    ASSERT_STREQ(err->related[0].message, "Previously defined here");
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

TEST(add_multiple_related) {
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
    
    ASSERT_EQ(err->related_count, 3);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Fix Suggestion Tests
// ============================================================================

TEST(add_fix_suggestion) {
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
    
    ASSERT_EQ(err->fix_count, 1);
    ASSERT_EQ(err->fixes[0].type, FIX_RENAME);
    ASSERT_STREQ(err->fixes[0].description, "Did you mean 'counter'?");
    ASSERT_STREQ(err->fixes[0].replacement, "counter");
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

TEST(add_multiple_fixes) {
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
    
    ASSERT_EQ(err->fix_count, 2);
    ASSERT_EQ(err->fixes[0].type, FIX_CAST);
    ASSERT_EQ(err->fixes[1].type, FIX_ADD_TYPE);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Error Limit Tests
// ============================================================================

TEST(error_limit) {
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
        ASSERT_NOT_NULL(err);
    }
    
    ASSERT_FALSE(collector.limit_reached);
    
    // This should fail (over limit)
    SemanticError const* err = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                                  SEM_ERR_TYPE_MISMATCH, loc, "Over limit");
    ASSERT_NULL(err);
    ASSERT_TRUE(collector.limit_reached);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

TEST(should_continue_recovery_none) {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    semantic_error_set_recovery(&collector, RECOVERY_NONE);
    
    ASSERT_TRUE(semantic_error_should_continue(&collector));

    Location const loc = {1, 1, 0};
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_TYPE_MISMATCH, loc, "Error");
    
    ASSERT_FALSE(semantic_error_should_continue(&collector));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

TEST(should_continue_recovery_full) {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);
    semantic_error_set_recovery(&collector, RECOVERY_FULL);

    Location const loc = {1, 1, 0};
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                       SEM_ERR_TYPE_MISMATCH, loc, "Error");
    
    ASSERT_TRUE(semantic_error_should_continue(&collector));
    
    // But fatal should still stop
    semantic_error_add(&collector, SEMANTIC_SEVERITY_FATAL,
                       SEM_ERR_NAME_CIRCULAR_REF, loc, "Fatal");
    
    ASSERT_FALSE(semantic_error_should_continue(&collector));
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Severity Level Tests
// ============================================================================

TEST(severity_levels) {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {1, 1, 0};

    semantic_error_add(&collector, SEMANTIC_SEVERITY_HINT, SEM_HINT_PREFER_CONST, loc, "Hint");
    semantic_error_add(&collector, SEMANTIC_SEVERITY_INFO, SEM_WARN_UNUSED_VAR, loc, "Info");
    semantic_error_add(&collector, SEMANTIC_SEVERITY_WARNING, SEM_WARN_UNUSED_VAR, loc, "Warning");
    semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR, SEM_ERR_TYPE_MISMATCH, loc, "Error");
    
    ASSERT_EQ(collector.hint_count, 1);
    ASSERT_EQ(collector.info_count, 1);
    ASSERT_EQ(collector.warning_count, 1);
    ASSERT_EQ(collector.error_count_by_severity, 1);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Name Helper Tests
// ============================================================================

TEST(severity_names) {
    ASSERT_STREQ(semantic_severity_name(SEMANTIC_SEVERITY_HINT), "hint");
    ASSERT_STREQ(semantic_severity_name(SEMANTIC_SEVERITY_INFO), "info");
    ASSERT_STREQ(semantic_severity_name(SEMANTIC_SEVERITY_WARNING), "warning");
    ASSERT_STREQ(semantic_severity_name(SEMANTIC_SEVERITY_ERROR), "error");
    ASSERT_STREQ(semantic_severity_name(SEMANTIC_SEVERITY_FATAL), "fatal");
    return true;
}

TEST(category_names) {
    ASSERT_STREQ(semantic_category_name(SEMANTIC_CAT_TYPE), "type");
    ASSERT_STREQ(semantic_category_name(SEMANTIC_CAT_NAME), "name");
    ASSERT_STREQ(semantic_category_name(SEMANTIC_CAT_SCOPE), "scope");
    ASSERT_STREQ(semantic_category_name(SEMANTIC_CAT_DECLARATION), "declaration");
    return true;
}

TEST(error_code_names) {
    ASSERT_STREQ(semantic_error_code_name(SEM_ERR_TYPE_MISMATCH), "type_mismatch");
    ASSERT_STREQ(semantic_error_code_name(SEM_ERR_NAME_UNDEFINED), "undefined");
    ASSERT_STREQ(semantic_error_code_name(SEM_ERR_SCOPE_BREAK_OUTSIDE), "break_outside_loop");
    ASSERT_STREQ(semantic_error_code_name(SEM_WARN_UNUSED_VAR), "unused_variable");
    return true;
}

TEST(fix_type_names) {
    ASSERT_STREQ(semantic_fix_type_name(FIX_NONE), "none");
    ASSERT_STREQ(semantic_fix_type_name(FIX_REPLACE), "replace");
    ASSERT_STREQ(semantic_fix_type_name(FIX_RENAME), "rename");
    ASSERT_STREQ(semantic_fix_type_name(FIX_CAST), "cast");
    return true;
}

// ============================================================================
// Error Category Tests
// ============================================================================

TEST(error_categories) {
    Arena arena;
    arena_init(&arena, 4096);
    
    SemanticErrorCollector collector;
    semantic_error_collector_init(&collector, &arena);

    Location const loc = {1, 1, 0};

    // Type error
    SemanticError const* err1 =
        semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR, SEM_ERR_TYPE_MISMATCH, loc, "Type");
    ASSERT_EQ(err1->category, SEMANTIC_CAT_TYPE);
    
    // Name error
    SemanticError const* err2 = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                                   SEM_ERR_NAME_UNDEFINED, loc, "Name");
    ASSERT_EQ(err2->category, SEMANTIC_CAT_NAME);
    
    // Scope error
    SemanticError const* err3 = semantic_error_add(&collector, SEMANTIC_SEVERITY_ERROR,
                                                   SEM_ERR_SCOPE_BREAK_OUTSIDE, loc, "Scope");
    ASSERT_EQ(err3->category, SEMANTIC_CAT_SCOPE);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Source Context Tests
// ============================================================================

TEST(source_context) {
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

    ASSERT_NOT_NULL(err->source_line);
    // Source line should be "let y = x + foo"
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Error Format Tests
// ============================================================================

TEST(error_format) {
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

    ASSERT_TRUE(len > 0);
    ASSERT_TRUE(strstr(buffer, "test.vj") != nullptr);
    ASSERT_TRUE(strstr(buffer, "10:5") != nullptr);
    ASSERT_TRUE(strstr(buffer, "Type mismatch") != nullptr);
    
    type_context_destroy(&type_ctx);
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Error Get Tests
// ============================================================================

TEST(get_error) {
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
    
    ASSERT_NOT_NULL(err0);
    ASSERT_NOT_NULL(err1);
    ASSERT_NULL(err2);
    
    ASSERT_EQ(err0->code, SEM_ERR_TYPE_MISMATCH);
    ASSERT_EQ(err1->code, SEM_ERR_NAME_UNDEFINED);
    
    semantic_error_collector_destroy(&collector);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Main
// ============================================================================

static void run_error_initialization_tests(void) {
    printf("Collector Initialization Tests:\n");
    RUN_TEST(collector_init);
    RUN_TEST(collector_init_null);
    RUN_TEST(collector_reset);

}

static void run_error_adding_tests(void) {
    printf("\nError Adding Tests:\n");
    RUN_TEST(add_error);
    RUN_TEST(add_warning);
    RUN_TEST(add_multiple_errors);
    RUN_TEST(add_type_error);
    RUN_TEST(add_name_error);

}

static void run_error_related_tests(void) {
    printf("\nRelated Info Tests:\n");
    RUN_TEST(add_related_info);
    RUN_TEST(add_multiple_related);

}

static void run_error_fix_tests(void) {
    printf("\nFix Suggestion Tests:\n");
    RUN_TEST(add_fix_suggestion);
    RUN_TEST(add_multiple_fixes);
}

static void run_error_recovery_tests(void) {
    printf("\nError Limit Tests:\n");
    RUN_TEST(error_limit);
    RUN_TEST(should_continue_recovery_none);
    RUN_TEST(should_continue_recovery_full);

}

static void run_error_severity_tests(void) {
    printf("\nSeverity Level Tests:\n");
    RUN_TEST(severity_levels);

}

static void run_error_name_tests(void) {
    printf("\nName Helper Tests:\n");
    RUN_TEST(severity_names);
    RUN_TEST(category_names);
    RUN_TEST(error_code_names);
    RUN_TEST(fix_type_names);

}

static void run_error_category_tests(void) {
    printf("\nError Category Tests:\n");
    RUN_TEST(error_categories);

}

static void run_error_context_tests(void) {
    printf("\nSource Context Tests:\n");
    RUN_TEST(source_context);

}

static void run_error_format_tests(void) {
    printf("\nError Format Tests:\n");
    RUN_TEST(error_format);
    RUN_TEST(get_error);
}

int main(void) {
    printf("Running Semantic Error Recovery Tests\n");
    printf("=====================================\n\n");

    run_error_initialization_tests();
    run_error_adding_tests();
    run_error_related_tests();
    run_error_fix_tests();
    run_error_recovery_tests();
    run_error_severity_tests();
    run_error_name_tests();
    run_error_category_tests();
    run_error_context_tests();
    run_error_format_tests();
    
    printf("\n=====================================\n");
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);
    printf("Total: %d\n", tests_passed + tests_failed);
    
    return tests_failed > 0 ? 1 : 0;
}
