/**
 * @file dfa_state.cpp
 * @brief C++20 backend for DFA state and transition table (Phase 4 migration)
 *
 * Key improvements over the C implementation:
 *
 *   TransitionTable: Replace manual arena-based capacity-doubling array with
 *   a std::vector<DFAState*> in a parser-private context.
 *
 *   DFAState transitions: Kept as a C linked list (each state has typically
 *   < 20 transitions; linear search is negligible vs. DFA dispatch overhead,
 *   and the linked list avoids per-state heap allocation / destructor issues
 *   with arena-allocated nodes).
 *
 * ABI strategy:
 *   - TransitionTable keeps only an opaque context pointer in the public
 *     layout; all mutable storage is private to this C++20 implementation.
 *   - No new public API is added.
 */

#include "vj/arena.hpp"
#include "vj/token.hpp"
#include "vj/parser/dfa_state_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <vector>
#include <new>

struct DFATransition {
    DFATokenKind token_type;
    DFAState* target;
    DFATransition* next;
};

struct DFAStateContext {
    int state_id = 0;
    DFAStateType type = DFAStateType::Normal;
    int predicted_alt = -1;
    DFATransition* transitions = nullptr;
    DFAState* default_target = nullptr;
    bool is_conflict_state = false;
    int* conflicting_alts = nullptr;
    int conflict_count = 0;
};

struct TransitionTableContext {
    std::vector<DFAState*> vec;
    int state_count = 0;
    int capacity = 0;
    Arena* arena = nullptr;
};

namespace vj::parser {


// ============================================================================
// TransitionTable impl (heap-allocated vector backing)
// ============================================================================

static inline TransitionTableContext* context(TransitionTable* table) {
    return table ? table->context : nullptr;
}

static inline const TransitionTableContext* context(const TransitionTable* table) {
    return table ? table->context : nullptr;
}

static inline DFAStateContext* state_context(DFAState* state) {
    return state ? state->context : nullptr;
}

static inline const DFAStateContext* state_context(const DFAState* state) {
    return state ? state->context : nullptr;
}

// ============================================================================
// DFAState API
// ============================================================================

DFAState* dfa_state_create_impl(Arena* arena, int state_id, DFAStateType type) {
    if (!arena) {
        return nullptr;
    }

    DFAState* state = static_cast<DFAState*>(arena_alloc(arena, sizeof(DFAState)));
    if (!state) {
        return nullptr;
    }

    DFAStateContext* context = new (std::nothrow) DFAStateContext();
    if (!context) {
        return nullptr;
    }
    context->state_id = state_id;
    context->type = type;
    state->context = context;

    return state;
}

void dfa_state_set_prediction_impl(DFAState* state, int alt_number) {
    if (DFAStateContext* context = state_context(state)) {
        context->type = DFAStateType::Accept;
        context->predicted_alt = alt_number;
    }
}

bool dfa_state_add_transition_impl(DFAState* state, DFATokenKind token_type, DFAState* target,
                                   Arena* arena) {
    DFAStateContext* context = state_context(state);
    if (!context || !target || !arena) {
        return false;
    }

    DFATransition* trans = static_cast<DFATransition*>(arena_alloc(arena, sizeof(DFATransition)));
    if (!trans) {
        return false;
    }

    trans->token_type = token_type;
    trans->target = target;
    trans->next = context->transitions;
    context->transitions = trans;

    return true;
}

void dfa_state_set_default_impl(DFAState* state, DFAState* target) {
    if (DFAStateContext* context = state_context(state)) {
        context->default_target = target;
    }
}

DFAState* dfa_state_get_transition_impl(const DFAState* state, DFATokenKind token_type) {
    const DFAStateContext* context = state_context(state);
    if (!context) {
        return nullptr;
    }

    for (DFATransition const* t = context->transitions; t; t = t->next) {
        if (t->token_type == token_type) {
            return t->target;
        }
    }

    return context->default_target;
}

bool dfa_state_mark_conflict_impl(DFAState* state, const int* alts, int count, Arena* arena) {
    DFAStateContext* context = state_context(state);
    if (!context || !alts || count <= 0 || !arena) {
        return false;
    }

    context->is_conflict_state = true;
    context->conflict_count = count;

    context->conflicting_alts = static_cast<int*>(arena_alloc(arena, count * sizeof(int)));
    if (!context->conflicting_alts) {
        return false;
    }

    memcpy(context->conflicting_alts, alts, count * sizeof(int));
    return true;
}

bool dfa_state_is_accept_impl(const DFAState* state) {
    const DFAStateContext* context = state_context(state);
    return context != nullptr && context->type == DFAStateType::Accept;
}

bool dfa_state_is_error_impl(const DFAState* state) {
    const DFAStateContext* context = state_context(state);
    return context != nullptr && context->type == DFAStateType::Error;
}

int dfa_state_transition_count_impl(const DFAState* state) {
    const DFAStateContext* context = state_context(state);
    if (!context) {
        return 0;
    }
    int count = 0;
    for (DFATransition const* t = context->transitions; t; t = t->next) {
        count++;
    }
    return count;
}

// ============================================================================
// TransitionTable API
// ============================================================================

TransitionTable* transition_table_create_impl(Arena* arena, int initial_capacity) {
    if (!arena || initial_capacity <= 0) {
        return nullptr;
    }

    void* raw = arena_alloc(arena, sizeof(TransitionTable));
    if (!raw) {
        return nullptr;
    }

    TransitionTable* table = static_cast<TransitionTable*>(raw);

    TransitionTableContext* table_context = new (std::nothrow) TransitionTableContext();
    if (!table_context) {
        return nullptr;
    }
    table_context->vec.reserve(static_cast<size_t>(initial_capacity));
    table_context->capacity = initial_capacity;
    table_context->arena = arena;

    table->context = table_context;

    return table;
}

bool transition_table_add_state_impl(TransitionTable* table, DFAState* state) {
    if (!table || !state) {
        return false;
    }

    TransitionTableContext* table_context = context(table);
    if (!table_context) {
        return false;
    }
    const DFAStateContext* state_context_value = state_context(state);
    if (!state_context_value) {
        return false;
    }
    int const state_id = state_context_value->state_id;

    // Grow vector to accommodate state_id index
    if (state_id >= table_context->capacity) {
        int new_capacity = table_context->capacity > 0 ? table_context->capacity * 2 : 4;
        while (state_id >= new_capacity) {
            new_capacity *= 2;
        }
        if (state_id >= (int)table_context->vec.size()) {
            table_context->vec.resize(static_cast<size_t>(new_capacity), nullptr);
        }
        table_context->capacity = new_capacity;
    } else if (state_id >= (int)table_context->vec.size()) {
        table_context->vec.resize(static_cast<size_t>(table_context->capacity), nullptr);
    }

    table_context->vec[state_id] = state;
    if (state_id >= table_context->state_count) {
        table_context->state_count = state_id + 1;
    }

    return true;
}

DFAState* transition_table_get_state_impl(const TransitionTable* table, int state_id) {
    const TransitionTableContext* table_context = context(table);
    if (!table_context || state_id < 0 || state_id >= table_context->state_count) {
        return nullptr;
    }
    return table_context->vec[state_id];
}

int transition_table_size_impl(const TransitionTable* table) {
    const TransitionTableContext* table_context = context(table);
    return table_context ? table_context->state_count : 0;
}

}  // namespace vj::parser
