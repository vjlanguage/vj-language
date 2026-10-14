/**
 * @file test_generics_semantic.cpp
 * @brief Unit tests for generic semantic analysis (Week 13 test.hpp migration)
 */

#include "test.h"
#include <cstddef>
#include "test.hpp"

#include "vj/type.hpp"
using enum TypeKind;
#include "vj/type_checker.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"


namespace {

struct GenericsSemanticFixture : vj::test::TestFixture {
private:
    Arena test_arena{};
    TypeContext type_ctx{};
    SymbolTable* symbols = nullptr;
    TypeChecker checker{};

public:
    void SetUp() override {
        arena_init(&test_arena, static_cast<size_t>(1024) * 1024);
        type_context_init(&type_ctx, &test_arena);
        symbols = symbol_table_create();
        type_checker_init(&checker, &type_ctx, symbols, &test_arena);
    }

    void TearDown() override {
        type_checker_destroy(&checker);
        symbol_table_destroy(symbols);
        type_context_destroy(&type_ctx);
        arena_destroy_contents(&test_arena);
        symbols = nullptr;
    }

    TypeChecker& type_checker() { return checker; }
};

}  // namespace

// Test: Enter and exit generic context
TEST(test_generic_context_lifecycle) {
    vj::test::FixtureRunner<GenericsSemanticFixture> fx;

    // Initially not in generic context
    EXPECT(!type_checker_in_generic_context(&fx->type_checker()));

    // Enter generic context with T, U
    const char* params[] = {"T", "U"};
    size_t lengths[] = {1, 1};
    GenericContext const* ctx =
        type_checker_enter_generic(&fx->type_checker(), params, lengths, nullptr, 2);

    EXPECT(ctx != nullptr);
    EXPECT(type_checker_in_generic_context(&fx->type_checker()));

    // Exit generic context
    type_checker_exit_generic(&fx->type_checker());
    EXPECT(!type_checker_in_generic_context(&fx->type_checker()));
}

// Test: Look up type parameter in generic context
TEST(test_lookup_type_param) {
    vj::test::FixtureRunner<GenericsSemanticFixture> fx;

    // Enter generic context with T
    const char* params[] = {"T"};
    size_t lengths[] = {1};
    type_checker_enter_generic(&fx->type_checker(), params, lengths, nullptr, 1);

    // Look up T - should find it
    Type const* t = type_checker_lookup_type_param(&fx->type_checker(), "T", 1);
    EXPECT(t != nullptr);
    EXPECT(t->kind == TYPE_VAR);

    // Look up U - should not find it
    Type const* u = type_checker_lookup_type_param(&fx->type_checker(), "U", 1);
    EXPECT(u == nullptr);

    type_checker_exit_generic(&fx->type_checker());
}

// Test: Nested generic contexts
TEST(test_nested_generic_contexts) {
    vj::test::FixtureRunner<GenericsSemanticFixture> fx;

    // Enter outer context with T
    const char* outer_params[] = {"T"};
    size_t outer_lengths[] = {1};
    type_checker_enter_generic(&fx->type_checker(), outer_params, outer_lengths, nullptr, 1);

    Type const* outer_t = type_checker_lookup_type_param(&fx->type_checker(), "T", 1);
    EXPECT(outer_t != nullptr);

    // Enter inner context with U
    const char* inner_params[] = {"U"};
    size_t inner_lengths[] = {1};
    type_checker_enter_generic(&fx->type_checker(), inner_params, inner_lengths, nullptr, 1);

    // Can find both T and U
    Type const* inner_t = type_checker_lookup_type_param(&fx->type_checker(), "T", 1);
    Type const* inner_u = type_checker_lookup_type_param(&fx->type_checker(), "U", 1);
    EXPECT(inner_t != nullptr);
    EXPECT(inner_u != nullptr);
    EXPECT(inner_t == outer_t);  // Same T from outer context

    // Exit inner context
    type_checker_exit_generic(&fx->type_checker());

    // Can still find T, but not U
    Type const* after_t = type_checker_lookup_type_param(&fx->type_checker(), "T", 1);
    Type const* after_u = type_checker_lookup_type_param(&fx->type_checker(), "U", 1);
    EXPECT(after_t == outer_t);
    EXPECT(after_u == nullptr);

    type_checker_exit_generic(&fx->type_checker());
}

// Test: Resolve type parameter through type_checker_resolve_type
TEST(test_resolve_type_param) {
    vj::test::FixtureRunner<GenericsSemanticFixture> fx;

    // Enter generic context with T
    const char* params[] = {"T"};
    size_t lengths[] = {1};
    type_checker_enter_generic(&fx->type_checker(), params, lengths, nullptr, 1);

    // Resolve T as a type
    Type const* resolved = type_checker_resolve_type(&fx->type_checker(), "T", 1);
    EXPECT(resolved != nullptr);
    EXPECT(resolved->kind == TYPE_VAR);

    // Resolve int - should still work
    Type const* int_type = type_checker_resolve_type(&fx->type_checker(), "int", 3);
    EXPECT(int_type != nullptr);
    EXPECT(int_type->kind == TYPE_INT);

    type_checker_exit_generic(&fx->type_checker());

    // After exiting, T should not resolve
    Type const* not_found = type_checker_resolve_type(&fx->type_checker(), "T", 1);
    EXPECT(not_found->kind == TYPE_ERROR);
}

// Test: Type parameter shadowing in inner context
TEST(test_type_param_shadowing) {
    vj::test::FixtureRunner<GenericsSemanticFixture> fx;

    // Enter outer context with T
    const char* outer_params[] = {"T"};
    size_t outer_lengths[] = {1};
    type_checker_enter_generic(&fx->type_checker(), outer_params, outer_lengths, nullptr, 1);

    Type const* outer_t = type_checker_lookup_type_param(&fx->type_checker(), "T", 1);

    // Enter inner context with T (shadows outer T)
    const char* inner_params[] = {"T"};
    size_t inner_lengths[] = {1};
    type_checker_enter_generic(&fx->type_checker(), inner_params, inner_lengths, nullptr, 1);

    Type const* inner_t = type_checker_lookup_type_param(&fx->type_checker(), "T", 1);
    EXPECT(inner_t != nullptr);
    EXPECT(inner_t != outer_t);  // Different T - inner shadows outer

    type_checker_exit_generic(&fx->type_checker());

    // After exit, back to outer T
    Type const* back_t = type_checker_lookup_type_param(&fx->type_checker(), "T", 1);
    EXPECT(back_t == outer_t);

    type_checker_exit_generic(&fx->type_checker());
}

// Test: SYMBOL_TYPE_PARAM kind exists
TEST(test_symbol_type_param_kind) {
    vj::test::FixtureRunner<GenericsSemanticFixture> const fx;

    // SYMBOL_TYPE_PARAM should be a valid symbol kind
    EXPECT(SYMBOL_TYPE_PARAM > SYMBOL_PARAMETER);
    EXPECT(SYMBOL_TYPE_PARAM < SYMBOL_STRUCT);
}
int main() {
    TEST_SUITE_BEGIN("Generic Semantic Analysis");
    RUN_TEST(test_generic_context_lifecycle);
    RUN_TEST(test_lookup_type_param);
    RUN_TEST(test_nested_generic_contexts);
    RUN_TEST(test_resolve_type_param);
    RUN_TEST(test_type_param_shadowing);
    RUN_TEST(test_symbol_type_param_kind);
    TEST_SUITE_END();
}
