/**
 * @file parse_state.hpp
 * @brief Parse state management for LL(*) parsing
 * @author VJ Language Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module manages the overall state during LL(*) parsing,
 * including token stream, memoization, error tracking, and
 * decision state management.
 */

#ifndef VJ_PARSE_STATE_HPP
#define VJ_PARSE_STATE_HPP

#include "token_stream.hpp"
#include "memo_table.hpp"
#include "vj/arena.hpp"
#include <stddef.h>
#include <stdbool.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct ErrorContext;
struct ParseStateConfig;
struct DecisionStateContext;

// ============================================================================
// Decision State
// ============================================================================

/**
 * @brief State for a decision point in the grammar
 * 
 * Each decision point (where multiple alternatives exist) has a
 * decision state that tracks parser statistics.
 */
struct DecisionState {
    DecisionStateContext* context; /**< Parser-private decision statistics */
};

// ============================================================================
// Parse State
// ============================================================================

/**
 * @brief Overall parsing state for LL(*)
 * 
 * Manages all the state needed during parsing, including token stream,
 * memoization, error tracking, and decision states.
 */
struct ParseState {
    TokenStream* stream;      /**< Token stream */
    MemoTable* memo;          /**< Memoization table */
    ErrorContext* errors;     /**< Error tracking context */
    Arena* arena;             /**< Memory arena */
    
    ParseStateConfig* config;   /**< Parser-private C++ configuration/state */
};

// ============================================================================
// Parse State API
// ============================================================================

/**
 * @brief Create a new parse state
 * 
 * @param stream Token stream
 * @param arena Memory arena
 * @return Newly created parse state, or NULL on failure
 * 
 * @code
 * Lexer lexer;
 * lexer_init(&lexer, source);
 * 
 * Arena arena;
 * arena_init(&arena, 1024 * 1024);
 * 
 * TokenStream* stream = token_stream_create(&lexer, &arena);
 * ParseState* state = parse_state_create(stream, &arena);
 * 
 * // Use state for parsing...
 * 
 * parse_state_destroy(state);
 * @endcode
 */
ParseState* parse_state_create(TokenStream* stream, Arena* arena);

/**
 * @brief Initialize a pre-allocated parse state
 * 
 * @param state Parse state to initialize
 * @param stream Token stream
 * @param arena Memory arena
 * @return true on success, false on failure
 */
bool parse_state_init(ParseState* state, TokenStream* stream, Arena* arena);

/**
 * @brief Destroy a parse state
 * 
 * @param state Parse state to destroy
 */
void parse_state_destroy(ParseState* state);

/**
 * @brief Reset parse state for reuse
 * 
 * @param state Parse state to reset
 * 
 * @note Clears memoization, resets token stream, clears errors
 */
void parse_state_reset(ParseState* state);

// ============================================================================
// Decision State Management
// ============================================================================

/**
 * @brief Get or create a decision state
 * 
 * @param state Parse state
 * @param decision_number Decision identifier
 * @param alt_count Number of alternatives
 * @return Decision state, or NULL on failure
 */
DecisionState* parse_state_get_decision(ParseState* state, int decision_number,
                                         int alt_count);

/**
 * @brief Record a prediction decision
 * 
 * @param state Parse state
 * @param decision_number Decision identifier
 * @param alternative Alternative number chosen
 * @param lookahead_used Lookahead depth used
 */
void parse_state_record_prediction(ParseState* state, int decision_number,
                                    int alternative, int lookahead_used);

/**
 * @brief Record a prediction conflict
 * 
 * @param state Parse state
 * @param decision_number Decision identifier
 */
void parse_state_record_conflict(ParseState* state, int decision_number);

// ============================================================================
// Recursion Tracking
// ============================================================================

/**
 * @brief Enter a parse rule (increment recursion depth)
 * 
 * @param state Parse state
 * @return true if recursion limit not exceeded, false otherwise
 */
bool parse_state_enter_rule(ParseState* state);

/**
 * @brief Exit a parse rule (decrement recursion depth)
 * 
 * @param state Parse state
 */
void parse_state_exit_rule(ParseState* state);

/**
 * @brief Get current recursion depth
 * 
 * @param state Parse state
 * @return Current recursion depth
 */
int parse_state_recursion_depth(const ParseState* state);

/**
 * @brief Set maximum recursion depth
 * 
 * @param state Parse state
 * @param max_depth Maximum depth (0 = unlimited)
 */
void parse_state_set_max_recursion(ParseState* state, int max_depth);

// ============================================================================
// Flags and Options
// ============================================================================

/**
 * @brief Enable or disable memoization
 * 
 * @param state Parse state
 * @param enable true to enable, false to disable
 */
void parse_state_enable_memoization(ParseState* state, bool enable);

/**
 * @brief Enable or disable prediction caching
 * 
 * @param state Parse state
 * @param enable true to enable, false to disable
 */
void parse_state_enable_prediction_cache(ParseState* state, bool enable);

/**
 * @brief Enable or disable prediction tracing
 * 
 * @param state Parse state
 * @param enable true to enable, false to disable
 */
void parse_state_enable_trace(ParseState* state, bool enable);

/**
 * @brief Check if memoization is enabled
 * 
 * @param state Parse state
 * @return true if enabled
 */
bool parse_state_memoization_enabled(const ParseState* state);

// ============================================================================
// Statistics
// ============================================================================

/**
 * @brief Print parse state statistics
 * 
 * @param state Parse state
 */
void parse_state_print_stats(const ParseState* state);

/**
 * @brief Get total number of predictions made
 * 
 * @param state Parse state
 * @return Total prediction count across all decisions
 */
size_t parse_state_total_predictions(const ParseState* state);

/**
 * @brief Get total number of conflicts encountered
 * 
 * @param state Parse state
 * @return Total conflict count across all decisions
 */
size_t parse_state_total_conflicts(const ParseState* state);

/**
 * @brief Get maximum lookahead used across all decisions
 * 
 * @param state Parse state
 * @return Maximum lookahead depth
 */
int parse_state_max_lookahead(const ParseState* state);

#endif // VJ_PARSE_STATE_H
