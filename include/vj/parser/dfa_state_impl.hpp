#pragma once

#include "vj/dfa_state.hpp"

namespace vj::parser {

DFAState* dfa_state_create_impl(Arena* arena, int state_id, DFAStateType type);
void dfa_state_set_prediction_impl(DFAState* state, int alt_number);
bool dfa_state_add_transition_impl(DFAState* state, DFATokenKind token_type,
                                    DFAState* target, Arena* arena);
void dfa_state_set_default_impl(DFAState* state, DFAState* target);
DFAState* dfa_state_get_transition_impl(const DFAState* state, DFATokenKind token_type);
bool dfa_state_mark_conflict_impl(DFAState* state, const int* alts, int count, Arena* arena);
bool dfa_state_is_accept_impl(const DFAState* state);
bool dfa_state_is_error_impl(const DFAState* state);
int dfa_state_transition_count_impl(const DFAState* state);

TransitionTable* transition_table_create_impl(Arena* arena, int initial_capacity);
bool transition_table_add_state_impl(TransitionTable* table, DFAState* state);
DFAState* transition_table_get_state_impl(const TransitionTable* table, int state_id);
int transition_table_size_impl(const TransitionTable* table);

}  // namespace vj::parser
