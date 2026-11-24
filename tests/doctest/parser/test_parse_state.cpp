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
#include <utility>

#include "doctest/doctest.h"

// ============================================================================
// Tests
// ============================================================================

TEST_CASE("create_and_destroy") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");

    vj::TokenStreamGuard stream_guard(token_stream_create(&lexer, &arena));
    TokenStream* stream = stream_guard.raw();
    REQUIRE(stream != nullptr);

    ParseState* state = parse_state_create(stream, &arena);
    REQUIRE(state != nullptr);
    REQUIRE(state->stream == stream);
    REQUIRE(state->memo != nullptr);
    REQUIRE(0 == vj::parser::parse_state_recursion_depth_impl(state));
    REQUIRE(vj::parser::parse_state_memoization_enabled_impl(state));

    parse_state_destroy(state);
    arena_destroy_contents(&arena);
}

TEST_CASE("recursion_tracking") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "test");

    vj::TokenStreamGuard stream_guard(token_stream_create(&lexer, &arena));
    TokenStream* stream = stream_guard.raw();
    ParseState* state = parse_state_create(stream, &arena);

    // Initial depth is 0
    REQUIRE(0 == parse_state_recursion_depth(state));

    // Enter rules
    REQUIRE(parse_state_enter_rule(state));
    REQUIRE(1 == parse_state_recursion_depth(state));

    REQUIRE(parse_state_enter_rule(state));
    REQUIRE(2 == parse_state_recursion_depth(state));

    REQUIRE(parse_state_enter_rule(state));
    REQUIRE(3 == parse_state_recursion_depth(state));

    // Exit rules
    parse_state_exit_rule(state);
    REQUIRE(2 == parse_state_recursion_depth(state));

    parse_state_exit_rule(state);
    REQUIRE(1 == parse_state_recursion_depth(state));

    parse_state_exit_rule(state);
    REQUIRE(0 == parse_state_recursion_depth(state));

    arena_destroy_contents(&arena);
}

TEST_CASE("recursion_limit") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "test");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);

    // Set low recursion limit
    parse_state_set_max_recursion(state, 5);

    // Can enter up to 5 times
    REQUIRE(parse_state_enter_rule(state));
    REQUIRE(parse_state_enter_rule(state));
    REQUIRE(parse_state_enter_rule(state));
    REQUIRE(parse_state_enter_rule(state));
    REQUIRE(parse_state_enter_rule(state));

    // 6th entry should fail
    REQUIRE(!parse_state_enter_rule(state));

    arena_destroy_contents(&arena);
}

TEST_CASE("decision_state_creation") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "test");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);

    // Get decision state (creates if doesn't exist)
    DecisionState const* ds = parse_state_get_decision(state, 5, 3);
    REQUIRE(ds != nullptr);
    REQUIRE(5 == vj::parser::decision_number_impl(ds));
    REQUIRE(3 == vj::parser::decision_alternative_count_impl(ds));
    REQUIRE(0 == vj::parser::decision_prediction_count_impl(ds));

    // Getting same decision should return same object
    DecisionState const* ds_again = parse_state_get_decision(state, 5, 3);
    REQUIRE(ds == ds_again);

    arena_destroy_contents(&arena);
}

TEST_CASE("multiple_decisions") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "test");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);

    // Create multiple decision states
    DecisionState const* ds1 = parse_state_get_decision(state, 1, 2);
    DecisionState const* ds2 = parse_state_get_decision(state, 2, 3);
    DecisionState const* ds3 = parse_state_get_decision(state, 3, 4);

    REQUIRE(ds1 != nullptr);
    REQUIRE(ds2 != nullptr);
    REQUIRE(ds3 != nullptr);

    REQUIRE(1 == vj::parser::decision_number_impl(ds1));
    REQUIRE(2 == vj::parser::decision_number_impl(ds2));
    REQUIRE(3 == vj::parser::decision_number_impl(ds3));

    arena_destroy_contents(&arena);
}

TEST_CASE("record_prediction") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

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
    REQUIRE(ds != nullptr);
    REQUIRE(3 == vj::parser::decision_prediction_count_impl(ds));
    REQUIRE(3 == vj::parser::decision_max_lookahead_impl(ds));

    arena_destroy_contents(&arena);
}

TEST_CASE("record_conflict") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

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
    REQUIRE(ds != nullptr);
    REQUIRE(3 == vj::parser::decision_conflict_count_impl(ds));

    arena_destroy_contents(&arena);
}

TEST_CASE("flags") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "test");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);

    // Memoization should be enabled by default
    REQUIRE(parse_state_memoization_enabled(state));

    // Disable memoization
    parse_state_enable_memoization(state, false);
    REQUIRE(!parse_state_memoization_enabled(state));

    // Re-enable
    parse_state_enable_memoization(state, true);
    REQUIRE(parse_state_memoization_enabled(state));

    arena_destroy_contents(&arena);
}

TEST_CASE("reset") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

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
    REQUIRE(2 == parse_state_recursion_depth(state));
    REQUIRE(memo_entry_count(state->memo) > 0);

    DecisionState const* ds_before = parse_state_get_decision(state, 1, 0);
        REQUIRE(2 == vj::parser::decision_prediction_count_impl(ds_before));

    // Reset
    parse_state_reset(state);

    // State should be cleared
    REQUIRE(0 == parse_state_recursion_depth(state));
    REQUIRE(0 == memo_entry_count(state->memo));

    // Re-fetch decision state and check it's cleared
    DecisionState const* ds_after = parse_state_get_decision(state, 1, 0);
        REQUIRE(0 == vj::parser::decision_prediction_count_impl(ds_after));

    arena_destroy_contents(&arena);
}

TEST_CASE("statistics") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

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
    REQUIRE(5 == parse_state_total_predictions(state));
    REQUIRE(2 == parse_state_total_conflicts(state));
    REQUIRE(5 == parse_state_max_lookahead(state));

    arena_destroy_contents(&arena);
}

TEST_CASE("decision_expansion") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(1024) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "test");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState* state = parse_state_create(stream, &arena);

    // Create many decision states (more than initial capacity)
    for (int i = 0; i < 100; i++) {
        DecisionState const* ds = parse_state_get_decision(state, i, 2);
        REQUIRE(ds != nullptr);
        REQUIRE(i == vj::parser::decision_number_impl(ds));
    }

    // Verify all are still accessible
    for (int i = 0; i < 100; i++) {
        DecisionState const* ds = parse_state_get_decision(state, i, 0);
        REQUIRE(ds != nullptr);
        REQUIRE(i == vj::parser::decision_number_impl(ds));
    }

    arena_destroy_contents(&arena);
}

TEST_CASE("memoization_integration") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "test");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    ParseState const* state = parse_state_create(stream, &arena);

    // Store parse results in memo table
    memo_store(state->memo, 1, 10, 0, 15, false);
    memo_store(state->memo, 2, 20, 1, 25, false);

    // Verify lookups work
    MemoEntry const* e1 = memo_lookup(state->memo, 1, 10);
    REQUIRE(e1 != nullptr);
    REQUIRE(0 == e1->alt_taken);

    MemoEntry const* e2 = memo_lookup(state->memo, 2, 20);
    REQUIRE(e2 != nullptr);
    REQUIRE(1 == e2->alt_taken);

    // Miss should return nullptr
    MemoEntry const* e3 = memo_lookup(state->memo, 3, 30);
    REQUIRE(e3 == nullptr);

    arena_destroy_contents(&arena);
}

TEST_CASE("trace_predictions") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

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

TEST_CASE("raii_handle") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "test");
    TokenStream* stream = token_stream_create(&lexer, &arena);

    {
        vj::parser::ParseStateHandle handle(stream, &arena);
        REQUIRE(handle.valid());
        REQUIRE(0 == handle.recursion_depth());
        REQUIRE(1000 == handle.max_recursion_depth());
        REQUIRE(handle.memoization_enabled());
        vj::parser::ParserTokenView current = handle.current_token();
        REQUIRE(current.is_valid());
        REQUIRE(current.is(TOKEN_IDENTIFIER));
        REQUIRE(current.lexeme == "test");
        REQUIRE(1 == current.location.line);

        vj::parser::ParseStateHandle moved(std::move(handle));
        REQUIRE(!handle.valid());
        REQUIRE(moved.valid());
        REQUIRE(0 == moved.recursion_depth());
        REQUIRE(moved.current_token().lexeme == "test");
    }

    arena_destroy_contents(&arena);
}

