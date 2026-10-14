/**
 * @file test_parse_state.cpp
 * @brief Unit tests for parse state management
 */

#include "vj/memo_table.hpp"
#include "vj/parser/parse_state.hpp"
#include "vj/token_stream_view.hpp"
#include "vj/parser/parse_state_impl.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/parse_state.hpp"
#include "vj/token_stream.hpp"
#include "vj/lexer.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <utility>


// Test helper macros
#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running test_%s...", #name); \
    test_##name(); \
    printf(" PASSED\n"); \
} while(0)

#define ASSERT(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "\nAssertion failed: %s\n", #condition); \
        fprintf(stderr, "  File: %s:%d\n", __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(expected, actual) do { \
    if ((expected) != (actual)) { \
        fprintf(stderr, "\nAssertion failed: expected %ld, got %ld\n", \
                (long)(expected), (long)(actual)); \
        fprintf(stderr, "  File: %s:%d\n", __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_NULL(ptr) ASSERT((ptr) == nullptr)
#define ASSERT_NOT_NULL(ptr) ASSERT((ptr) != nullptr)

// ============================================================================
// Tests
// ============================================================================

TEST(create_and_destroy) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    vj::TokenStreamGuard stream_guard(token_stream_create(&lexer, &arena));
    TokenStream* stream = stream_guard.raw();
    ASSERT_NOT_NULL(stream);
    
    ParseState* state = parse_state_create(stream, &arena);
    ASSERT_NOT_NULL(state);
    ASSERT(state->stream == stream);
    ASSERT_NOT_NULL(state->memo);
    ASSERT_EQ(0, vj::parser::parse_state_recursion_depth_impl(state));
    ASSERT(vj::parser::parse_state_memoization_enabled_impl(state));
    
    parse_state_destroy(state);
    arena_destroy_contents(&arena);
}

TEST(recursion_tracking) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    vj::TokenStreamGuard stream_guard(token_stream_create(&lexer, &arena));
    TokenStream* stream = stream_guard.raw();
    ParseState* state = parse_state_create(stream, &arena);
    
    // Initial depth is 0
    ASSERT_EQ(0, parse_state_recursion_depth(state));
    
    // Enter rules
    ASSERT(parse_state_enter_rule(state));
    ASSERT_EQ(1, parse_state_recursion_depth(state));
    
    ASSERT(parse_state_enter_rule(state));
    ASSERT_EQ(2, parse_state_recursion_depth(state));
    
    ASSERT(parse_state_enter_rule(state));
    ASSERT_EQ(3, parse_state_recursion_depth(state));
    
    // Exit rules
    parse_state_exit_rule(state);
    ASSERT_EQ(2, parse_state_recursion_depth(state));
    
    parse_state_exit_rule(state);
    ASSERT_EQ(1, parse_state_recursion_depth(state));
    
    parse_state_exit_rule(state);
    ASSERT_EQ(0, parse_state_recursion_depth(state));
    
    arena_destroy_contents(&arena);
}

TEST(recursion_limit) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Set low recursion limit
    parse_state_set_max_recursion(state, 5);
    
    // Can enter up to 5 times
    ASSERT(parse_state_enter_rule(state));
    ASSERT(parse_state_enter_rule(state));
    ASSERT(parse_state_enter_rule(state));
    ASSERT(parse_state_enter_rule(state));
    ASSERT(parse_state_enter_rule(state));
    
    // 6th entry should fail
    ASSERT(!parse_state_enter_rule(state));
    
    arena_destroy_contents(&arena);
}

TEST(decision_state_creation) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Get decision state (creates if doesn't exist)
    DecisionState const* ds = parse_state_get_decision(state, 5, 3);
    ASSERT_NOT_NULL(ds);
    ASSERT_EQ(5, vj::parser::decision_number_impl(ds));
    ASSERT_EQ(3, vj::parser::decision_alternative_count_impl(ds));
    ASSERT_EQ(0, vj::parser::decision_prediction_count_impl(ds));
    
    // Getting same decision should return same object
    DecisionState const* ds_again = parse_state_get_decision(state, 5, 3);
    ASSERT(ds == ds_again);
    
    arena_destroy_contents(&arena);
}

TEST(multiple_decisions) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Create multiple decision states
    DecisionState const* ds1 = parse_state_get_decision(state, 1, 2);
    DecisionState const* ds2 = parse_state_get_decision(state, 2, 3);
    DecisionState const* ds3 = parse_state_get_decision(state, 3, 4);

    ASSERT_NOT_NULL(ds1);
    ASSERT_NOT_NULL(ds2);
    ASSERT_NOT_NULL(ds3);
    
    ASSERT_EQ(1, vj::parser::decision_number_impl(ds1));
    ASSERT_EQ(2, vj::parser::decision_number_impl(ds2));
    ASSERT_EQ(3, vj::parser::decision_number_impl(ds3));
    
    arena_destroy_contents(&arena);
}

TEST(record_prediction) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Record predictions
    parse_state_record_prediction(state, 5, 0, 1);
    parse_state_record_prediction(state, 5, 1, 2);
    parse_state_record_prediction(state, 5, 0, 3);
    
    // Get decision state and verify
    DecisionState const* ds = parse_state_get_decision(state, 5, 0);
    ASSERT_NOT_NULL(ds);
    ASSERT_EQ(3, vj::parser::decision_prediction_count_impl(ds));
    ASSERT_EQ(3, vj::parser::decision_max_lookahead_impl(ds));
    
    arena_destroy_contents(&arena);
}

TEST(record_conflict) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Record conflicts
    parse_state_record_conflict(state, 10);
    parse_state_record_conflict(state, 10);
    parse_state_record_conflict(state, 10);
    
    // Get decision state and verify
    DecisionState const* ds = parse_state_get_decision(state, 10, 0);
    ASSERT_NOT_NULL(ds);
    ASSERT_EQ(3, vj::parser::decision_conflict_count_impl(ds));
    
    arena_destroy_contents(&arena);
}

TEST(flags) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Memoization should be enabled by default
    ASSERT(parse_state_memoization_enabled(state));
    
    // Disable memoization
    parse_state_enable_memoization(state, false);
    ASSERT(!parse_state_memoization_enabled(state));
    
    // Re-enable
    parse_state_enable_memoization(state, true);
    ASSERT(parse_state_memoization_enabled(state));
    
    arena_destroy_contents(&arena);
}

TEST(reset) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Consume some tokens
    token_stream_consume(stream);
    token_stream_consume(stream);
    
    // Enter some rules
    parse_state_enter_rule(state);
    parse_state_enter_rule(state);
    
    // Record some predictions
    parse_state_record_prediction(state, 1, 0, 1);
    parse_state_record_prediction(state, 1, 1, 2);
    
    // Store in memo table
    memo_store(state->memo, 5, 10, 0, 15, false);
    
    // Verify state before reset
    ASSERT_EQ(2, parse_state_recursion_depth(state));
    ASSERT(memo_entry_count(state->memo) > 0);

    DecisionState const* ds_before = parse_state_get_decision(state, 1, 0);
        ASSERT_EQ(2, vj::parser::decision_prediction_count_impl(ds_before));
    
    // Reset
    parse_state_reset(state);
    
    // State should be cleared
    ASSERT_EQ(0, parse_state_recursion_depth(state));
    ASSERT_EQ(0, memo_entry_count(state->memo));
    
    // Re-fetch decision state and check it's cleared
    DecisionState const* ds_after = parse_state_get_decision(state, 1, 0);
        ASSERT_EQ(0, vj::parser::decision_prediction_count_impl(ds_after));
    
    arena_destroy_contents(&arena);
}

TEST(statistics) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Record various predictions
    parse_state_record_prediction(state, 1, 0, 1);
    parse_state_record_prediction(state, 1, 1, 2);
    parse_state_record_prediction(state, 2, 0, 3);
    parse_state_record_prediction(state, 2, 1, 5);
    parse_state_record_prediction(state, 3, 0, 2);
    
    // Record conflicts
    parse_state_record_conflict(state, 1);
    parse_state_record_conflict(state, 2);
    
    // Verify totals
    ASSERT_EQ(5, parse_state_total_predictions(state));
    ASSERT_EQ(2, parse_state_total_conflicts(state));
    ASSERT_EQ(5, parse_state_max_lookahead(state));
    
    arena_destroy_contents(&arena);
}

TEST(decision_expansion) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(1024) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Create many decision states (more than initial capacity)
    for (int i = 0; i < 100; i++) {
        DecisionState const* ds = parse_state_get_decision(state, i, 2);
        ASSERT_NOT_NULL(ds);
        ASSERT_EQ(i, vj::parser::decision_number_impl(ds));
    }
    
    // Verify all are still accessible
    for (int i = 0; i < 100; i++) {
        DecisionState const* ds = parse_state_get_decision(state, i, 0);
        ASSERT_NOT_NULL(ds);
        ASSERT_EQ(i, vj::parser::decision_number_impl(ds));
    }
    
    arena_destroy_contents(&arena);
}

TEST(memoization_integration) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState const* state = parse_state_create(stream, &arena);

    // Store parse results in memo table
    memo_store(state->memo, 1, 10, 0, 15, false);
    memo_store(state->memo, 2, 20, 1, 25, false);
    
    // Verify lookups work
    MemoEntry const* e1 = memo_lookup(state->memo, 1, 10);
    ASSERT_NOT_NULL(e1);
    ASSERT_EQ(0, e1->alt_taken);

    MemoEntry const* e2 = memo_lookup(state->memo, 2, 20);
    ASSERT_NOT_NULL(e2);
    ASSERT_EQ(1, e2->alt_taken);
    
    // Miss should return nullptr
    MemoEntry const* e3 = memo_lookup(state->memo, 3, 30);
    ASSERT_NULL(e3);
    
    arena_destroy_contents(&arena);
}

TEST(trace_predictions) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "test");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);
    
    // Enable tracing (should not crash)
    parse_state_enable_trace(state, true);
    
    // Record predictions (will print trace output)
    parse_state_record_prediction(state, 1, 0, 1);
    parse_state_record_conflict(state, 1);
    
    // Disable tracing
    parse_state_enable_trace(state, false);
    
    arena_destroy_contents(&arena);
}

TEST(raii_handle) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "test");
    TokenStream* stream = token_stream_create(&lexer, &arena);

    {
        vj::parser::ParseStateHandle handle(stream, &arena);
        ASSERT(handle.valid());
        ASSERT_EQ(0, handle.recursion_depth());
        ASSERT_EQ(1000, handle.max_recursion_depth());
        ASSERT(handle.memoization_enabled());
        vj::parser::ParserTokenView current = handle.current_token();
        ASSERT(current.is_valid());
        ASSERT(current.is(TOKEN_IDENTIFIER));
        ASSERT(current.lexeme == "test");
        ASSERT_EQ(1, current.location.line);

        vj::parser::ParseStateHandle moved(std::move(handle));
        ASSERT(!handle.valid());
        ASSERT(moved.valid());
        ASSERT_EQ(0, moved.recursion_depth());
        ASSERT(moved.current_token().lexeme == "test");
    }

    arena_destroy_contents(&arena);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("Running parse state tests...\n\n");
    
    RUN_TEST(create_and_destroy);
    RUN_TEST(recursion_tracking);
    RUN_TEST(recursion_limit);
    RUN_TEST(decision_state_creation);
    RUN_TEST(multiple_decisions);
    RUN_TEST(record_prediction);
    RUN_TEST(record_conflict);
    RUN_TEST(flags);
    RUN_TEST(reset);
    RUN_TEST(statistics);
    RUN_TEST(decision_expansion);
    RUN_TEST(memoization_integration);
    RUN_TEST(trace_predictions);
    RUN_TEST(raii_handle);
    
    printf("\nAll tests passed! ✓\n");
    return 0;
}
