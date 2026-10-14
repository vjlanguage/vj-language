#include "vj/dfa_state_view.hpp"
#include "vj/parser/dfa_state_impl.hpp"

static DFATokenKind canonical_token_type(VJTokenType token_type) {
    return static_cast<DFATokenKind>(static_cast<int>(token_type));
}

DFAState* dfa_state_create(Arena* arena, int state_id, DFAStateType type) {
    return vj::parser::dfa_state_create_impl(arena, state_id, type);
}

void dfa_state_set_prediction(DFAState* state, int alt_number) {
    vj::parser::dfa_state_set_prediction_impl(state, alt_number);
}

bool dfa_state_add_transition(DFAState* state, VJTokenType token_type,
                               DFAState* target, Arena* arena) {
    return vj::parser::dfa_state_add_transition_impl(
        state, canonical_token_type(token_type), target, arena);
}
bool dfa_state_add_transition(DFAState* state, DFATokenKind token_type,
                               DFAState* target, Arena* arena) {
    return vj::parser::dfa_state_add_transition_impl(state, token_type, target, arena);
}

void dfa_state_set_default(DFAState* state, DFAState* target) {
    vj::parser::dfa_state_set_default_impl(state, target);
}

DFAState* dfa_state_get_transition(const DFAState* state, VJTokenType token_type) {
    return vj::parser::dfa_state_get_transition_impl(state, canonical_token_type(token_type));
}
DFAState* dfa_state_get_transition(const DFAState* state, DFATokenKind token_type) {
    return vj::parser::dfa_state_get_transition_impl(state, token_type);
}

bool dfa_state_mark_conflict(DFAState* state, const int* alts, int count, Arena* arena) {
    return vj::parser::dfa_state_mark_conflict_impl(state, alts, count, arena);
}

bool dfa_state_is_accept(const DFAState* state) {
    return vj::parser::dfa_state_is_accept_impl(state);
}

bool dfa_state_is_error(const DFAState* state) {
    return vj::parser::dfa_state_is_error_impl(state);
}

int dfa_state_transition_count(const DFAState* state) {
    return vj::parser::dfa_state_transition_count_impl(state);
}

TransitionTable* transition_table_create(Arena* arena, int initial_capacity) {
    return vj::parser::transition_table_create_impl(arena, initial_capacity);
}

bool transition_table_add_state(TransitionTable* table, DFAState* state) {
    return vj::parser::transition_table_add_state_impl(table, state);
}

DFAState* transition_table_get_state(const TransitionTable* table, int state_id) {
    return vj::parser::transition_table_get_state_impl(table, state_id);
}

int transition_table_size(const TransitionTable* table) {
    return vj::parser::transition_table_size_impl(table);
}
