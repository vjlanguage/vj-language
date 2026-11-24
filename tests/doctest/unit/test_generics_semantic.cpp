/**
 * @file test_generics_semantic.cpp
 * @brief Unit tests for generic semantic analysis
 */

#include "doctest/doctest.h"
#include <cstddef>

#include "vj/type.hpp"
using enum TypeKind;
#include "vj/type_checker.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"

namespace {

struct GenericsSemanticFixture {
private:
    Arena test_arena{};
    TypeContext type_ctx{};
    SymbolTable* symbols = nullptr;
    TypeChecker checker{};

public:
    GenericsSemanticFixture() {
        arena_init(&test_arena, static_cast<size_t>(1024) * 1024);
        type_context_init(&type_ctx, &test_arena);
        symbols = symbol_table_create();
        type_checker_init(&checker, &type_ctx, symbols, &test_arena);
    }

    ~GenericsSemanticFixture() {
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
TEST_CASE_FIXTURE(GenericsSemanticFixture, "test_generic_context_lifecycle") {

    // Initially not in generic context
    REQUIRE(!type_checker_in_generic_context(&type_checker()));

    // Enter generic context with T, U
    const char* params[] = {"T", "U"};
    size_t lengths[] = {1, 1};
    GenericContext const* ctx =
        type_checker_enter_generic(&type_checker(), params, lengths, nullptr, 2);

    REQUIRE(ctx != nullptr);
    REQUIRE(type_checker_in_generic_context(&type_checker()));

    // Exit generic context
    type_checker_exit_generic(&type_checker());
    REQUIRE(!type_checker_in_generic_context(&type_checker()));
}

// Test: Look up type parameter in generic context
TEST_CASE_FIXTURE(GenericsSemanticFixture, "test_lookup_type_param") {

    // Enter generic context with T
    const char* params[] = {"T"};
    size_t lengths[] = {1};
    type_checker_enter_generic(&type_checker(), params, lengths, nullptr, 1);

    // Look up T - should find it
    Type const* t = type_checker_lookup_type_param(&type_checker(), "T", 1);
    REQUIRE(t != nullptr);
    REQUIRE(t->kind == TYPE_VAR);

    // Look up U - should not find it
    Type const* u = type_checker_lookup_type_param(&type_checker(), "U", 1);
    REQUIRE(u == nullptr);

    type_checker_exit_generic(&type_checker());
}

// Test: Nested generic contexts
TEST_CASE_FIXTURE(GenericsSemanticFixture, "test_nested_generic_contexts") {

    // Enter outer context with T
    const char* outer_params[] = {"T"};
    size_t outer_lengths[] = {1};
    type_checker_enter_generic(&type_checker(), outer_params, outer_lengths, nullptr, 1);

    Type const* outer_t = type_checker_lookup_type_param(&type_checker(), "T", 1);
    REQUIRE(outer_t != nullptr);

    // Enter inner context with U
    const char* inner_params[] = {"U"};
    size_t inner_lengths[] = {1};
    type_checker_enter_generic(&type_checker(), inner_params, inner_lengths, nullptr, 1);

    // Can find both T and U
    Type const* inner_t = type_checker_lookup_type_param(&type_checker(), "T", 1);
    Type const* inner_u = type_checker_lookup_type_param(&type_checker(), "U", 1);
    REQUIRE(inner_t != nullptr);
    REQUIRE(inner_u != nullptr);
    REQUIRE(inner_t == outer_t);  // Same T from outer context

    // Exit inner context
    type_checker_exit_generic(&type_checker());

    // Can still find T, but not U
    Type const* after_t = type_checker_lookup_type_param(&type_checker(), "T", 1);
    Type const* after_u = type_checker_lookup_type_param(&type_checker(), "U", 1);
    REQUIRE(after_t == outer_t);
    REQUIRE(after_u == nullptr);

    type_checker_exit_generic(&type_checker());
}

// Test: Resolve type parameter through type_checker_resolve_type
TEST_CASE_FIXTURE(GenericsSemanticFixture, "test_resolve_type_param") {

    // Enter generic context with T
    const char* params[] = {"T"};
    size_t lengths[] = {1};
    type_checker_enter_generic(&type_checker(), params, lengths, nullptr, 1);

    // Resolve T as a type
    Type const* resolved = type_checker_resolve_type(&type_checker(), "T", 1);
    REQUIRE(resolved != nullptr);
    REQUIRE(resolved->kind == TYPE_VAR);

    // Resolve int - should still work
    Type const* int_type = type_checker_resolve_type(&type_checker(), "int", 3);
    REQUIRE(int_type != nullptr);
    REQUIRE(int_type->kind == TYPE_INT);

    type_checker_exit_generic(&type_checker());

    // After exiting, T should not resolve
    Type const* not_found = type_checker_resolve_type(&type_checker(), "T", 1);
    REQUIRE(not_found->kind == TYPE_ERROR);
}

// Test: Type parameter shadowing in inner context
TEST_CASE_FIXTURE(GenericsSemanticFixture, "test_type_param_shadowing") {

    // Enter outer context with T
    const char* outer_params[] = {"T"};
    size_t outer_lengths[] = {1};
    type_checker_enter_generic(&type_checker(), outer_params, outer_lengths, nullptr, 1);

    Type const* outer_t = type_checker_lookup_type_param(&type_checker(), "T", 1);

    // Enter inner context with T (shadows outer T)
    const char* inner_params[] = {"T"};
    size_t inner_lengths[] = {1};
    type_checker_enter_generic(&type_checker(), inner_params, inner_lengths, nullptr, 1);

    Type const* inner_t = type_checker_lookup_type_param(&type_checker(), "T", 1);
    REQUIRE(inner_t != nullptr);
    REQUIRE(inner_t != outer_t);  // Different T - inner shadows outer

    type_checker_exit_generic(&type_checker());

    // After exit, back to outer T
    Type const* back_t = type_checker_lookup_type_param(&type_checker(), "T", 1);
    REQUIRE(back_t == outer_t);

    type_checker_exit_generic(&type_checker());
}

// Test: SYMBOL_TYPE_PARAM kind exists
TEST_CASE_FIXTURE(GenericsSemanticFixture, "test_symbol_type_param_kind") {

    // SYMBOL_TYPE_PARAM should be a valid symbol kind
    REQUIRE(SYMBOL_TYPE_PARAM > SYMBOL_PARAMETER);
    REQUIRE(SYMBOL_TYPE_PARAM < SYMBOL_STRUCT);
}
