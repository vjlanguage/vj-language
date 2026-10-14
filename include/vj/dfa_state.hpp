/**
 * @file dfa_state.hpp
 * @brief DFA state representation for LL(*) lookahead
 * @author VJ Language Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module defines the state machine used for lookahead prediction
 * in LL(*) parsing. The DFA is built dynamically to determine which
 * alternative to take at each decision point.
 */

#ifndef VJ_DFA_STATE_HPP
#define VJ_DFA_STATE_HPP

#include "token.hpp"
#include "vj/arena.hpp"
#include "vj/lexer/lexer.hpp"
#include <stddef.h>
#include <stdbool.h>

using DFATokenKind = vj::lexer::TokenType;

// ============================================================================
// DFA State Types
// ============================================================================

/**
 * @brief Type of DFA state
 */
enum class DFAStateType : unsigned char {
    Normal,                /**< Normal state with transitions */
    Accept,                /**< Accept state (predicts alternative) */
    Error                  /**< Error state (no valid alternative) */
};

/**
 * @brief Forward declaration of DFA state
 */
struct DFAState;
struct DFAStateContext;
struct TransitionTableContext;

/**
 * @brief DFA transition on a token type
 */
/**
 * @brief DFA state in lookahead automaton
 */
struct DFAState {
    DFAStateContext* context;   /**< Parser-private state storage */
};

/**
 * @brief DFA transition table for efficient lookup
 */
struct TransitionTable {
    TransitionTableContext* context; /**< Parser-private table storage */
};

// ============================================================================
// DFA State API
// ============================================================================

/**
 * @brief Create a new DFA state
 * 
 * @param arena Memory arena
 * @param state_id Unique state identifier
 * @param type Type of state
 * @return Newly created state, or NULL on failure
 */
DFAState* dfa_state_create(Arena* arena, int state_id, DFAStateType type);

/**
 * @brief Set state as accept state with prediction
 * 
 * @param state DFA state
 * @param alt_number Alternative number to predict
 */
void dfa_state_set_prediction(DFAState* state, int alt_number);

/**
 * @brief Add a transition to the state
 * 
 * @param state Source state
 * @param token_type Token type that triggers transition
 * @param target Target state
 * @param arena Memory arena
 * @return true on success, false on failure
 */
bool dfa_state_add_transition(DFAState* state, VJTokenType token_type,
                               DFAState* target, Arena* arena);

/**
 * @brief Set default transition (taken if no specific transition matches)
 * 
 * @param state Source state
 * @param target Target state
 */
void dfa_state_set_default(DFAState* state, DFAState* target);

/**
 * @brief Find transition for given token type
 * 
 * @param state Source state
 * @param token_type Token type
 * @return Target state if found, default target if set, NULL otherwise
 */
DFAState* dfa_state_get_transition(const DFAState* state, VJTokenType token_type);

/**
 * @brief Mark state as conflict state
 * 
 * @param state DFA state
 * @param alts Array of conflicting alternative numbers
 * @param count Number of alternatives
 * @param arena Memory arena
 * @return true on success, false on failure
 */
bool dfa_state_mark_conflict(DFAState* state, const int* alts, int count,
                              Arena* arena);

/**
 * @brief Check if state is accept state
 * 
 * @param state DFA state
 * @return true if accept state
 */
bool dfa_state_is_accept(const DFAState* state);

/**
 * @brief Check if state is error state
 * 
 * @param state DFA state
 * @return true if error state
 */
bool dfa_state_is_error(const DFAState* state);

/**
 * @brief Get number of transitions from state
 * 
 * @param state DFA state
 * @return Number of transitions
 */
int dfa_state_transition_count(const DFAState* state);

// ============================================================================
// Transition Table API
// ============================================================================

/**
 * @brief Create a new transition table
 * 
 * @param arena Memory arena
 * @param initial_capacity Initial capacity
 * @return Newly created table, or NULL on failure
 */
TransitionTable* transition_table_create(Arena* arena, int initial_capacity);

/**
 * @brief Add a state to the table
 * 
 * @param table Transition table
 * @param state State to add
 * @return true on success, false on failure
 */
bool transition_table_add_state(TransitionTable* table, DFAState* state);

/**
 * @brief Get state by ID
 * 
 * @param table Transition table
 * @param state_id State identifier
 * @return State if found, NULL otherwise
 */
DFAState* transition_table_get_state(const TransitionTable* table, int state_id);

/**
 * @brief Get number of states in table
 * 
 * @param table Transition table
 * @return Number of states
 */
int transition_table_size(const TransitionTable* table);

#endif // VJ_DFA_STATE_H
