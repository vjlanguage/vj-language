/**
 * @file parse_state.cpp
 * @brief Parse state management — C++20 compilation
 *
 * Migration of src/parser/parse_state.c (404 LOC).
 * The state logic is owned by the C++ namespace; public C entrypoints are
 * isolated in parse_state_interop.cpp.
 *
 * C++20 changes vs parse_state.c:
 *  - Explicit void* casts removed (already present in original)
 *  - sizeof on array elements uses static_cast-friendly expressions
 *  - Otherwise identical to C version
 */

#include "vj/parser/parse_state_impl.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>
#include <cstdlib>
#include <cstring>
#include <new>
#include "vj/arena.hpp"
#include "vj/token_stream.hpp"
#include "vj/memo_table.hpp"

// ============================================================================
// Constants
// ============================================================================

static constexpr int INITIAL_DECISION_CAPACITY = 32;
struct DecisionStateContext {
    int decision_number = -1;
    int alternative_count = 0;
    int rule_id = -1;
    size_t prediction_count = 0;
    size_t conflict_count = 0;
    int max_lookahead_used = 0;
};

struct ParseStateConfig {
    int recursion_depth;
    int max_recursion_depth;
    bool enable_memoization;
    bool enable_prediction_cache;
    bool trace_predictions;
    std::vector<DecisionState*> decisions;
    int decision_count;
};

static constexpr int DEFAULT_MAX_RECURSION = 1000;

namespace vj::parser {

static ParseStateConfig* parse_state_config(ParseState* state) {
    return state ? state->config : nullptr;
}

static const ParseStateConfig* parse_state_config(const ParseState* state) {
    return state ? state->config : nullptr;
}

// ============================================================================
// Decision State Implementation
// ============================================================================

bool decision_state_init_impl(DecisionState* decision, int decision_number,
                              int alternative_count, int rule_id) noexcept {
    if (!decision) {
        return false;
    }
    DecisionStateContext* context = new (std::nothrow) DecisionStateContext();
    if (!context) {
        decision->context = nullptr;
        return false;
    }
    context->decision_number = decision_number;
    context->alternative_count = alternative_count;
    context->rule_id = rule_id;
    decision->context = context;
    return true;
}

void decision_state_destroy_impl(DecisionState* decision) noexcept {
    if (!decision) {
        return;
    }
    delete decision->context;
    decision->context = nullptr;
}

int decision_number_impl(const DecisionState* decision) noexcept {
    return decision && decision->context ? decision->context->decision_number : -1;
}

int decision_alternative_count_impl(const DecisionState* decision) noexcept {
    return decision && decision->context ? decision->context->alternative_count : 0;
}

int decision_rule_id_impl(const DecisionState* decision) noexcept {
    return decision && decision->context ? decision->context->rule_id : -1;
}

static DecisionState* decision_state_create(Arena* arena, int decision_number, int alt_count) {
    if (!arena) {
        return nullptr;
    }

    auto* ds = static_cast<DecisionState*>(arena_alloc(arena, sizeof(DecisionState)));
    if (!ds) {
        return nullptr;
    }

    if (!decision_state_init_impl(ds, decision_number, alt_count, -1)) {
        return nullptr;
    }

    return ds;
}

// ============================================================================
// Parse State Implementation
// ============================================================================

ParseState* parse_state_create_impl(TokenStream* stream, Arena* arena) {
    if (!stream || !arena) {
        return nullptr;
    }

    auto* state = static_cast<ParseState*>(arena_alloc(arena, sizeof(ParseState)));
    if (!state) {
        return nullptr;
    }

    if (!parse_state_init_impl(state, stream, arena)) {
        return nullptr;
    }

    return state;
}

bool parse_state_init_impl(ParseState* state, TokenStream* stream, Arena* arena) {
    if (!state || !stream || !arena) {
        return false;
    }

    state->stream = stream;
    state->arena = arena;
    state->errors = nullptr;  // Set by parser if needed
    state->config = static_cast<ParseStateConfig*>(arena_alloc(arena, sizeof(ParseStateConfig)));
    if (!state->config) {
        return false;
    }

    // Create memoization table
    state->memo = memo_table_create(arena);
    if (!state->memo) {
        return false;
    }

    // Initialize the internal decision-state collection. The public ParseState
    // ABI remains unchanged; only the parser-private configuration owns its
    // growing decision list through a typed C++ container.
    ParseStateConfig* config = parse_state_config(state);
    new (config) ParseStateConfig();
    config->decision_count = 0;
    config->decisions.resize(INITIAL_DECISION_CAPACITY, nullptr);

    state->config->recursion_depth = 0;
    state->config->max_recursion_depth = DEFAULT_MAX_RECURSION;
    state->config->enable_memoization = true;
    state->config->enable_prediction_cache = true;
    state->config->trace_predictions = false;

    return true;
}

void parse_state_destroy_impl(ParseState* state) {
    if (!state) {
        return;
    }

    if (state->memo) {
        memo_table_destroy(state->memo);
    }

    if (ParseStateConfig* config = parse_state_config(state)) {
        for (DecisionState* decision : config->decisions) {
            decision_state_destroy_impl(decision);
        }
        config->decisions.clear();
        config->~ParseStateConfig();
        state->config = nullptr;
    }

    // Memory managed by arena; just null out pointers
    state->stream = nullptr;
    state->memo = nullptr;
}

void parse_state_reset_impl(ParseState* state) {
    if (!state) {
        return;
    }

    if (state->memo) {
        memo_clear(state->memo);
    }
    if (state->stream) {
        token_stream_reset(state->stream);
    }

    if (ParseStateConfig* config = parse_state_config(state)) config->recursion_depth = 0;

    ParseStateConfig* config = parse_state_config(state);
    if (config) {
        for (DecisionState* decision : config->decisions) {
            if (decision) {
                if (DecisionStateContext* context = decision->context) {
                    context->prediction_count = 0;
                    context->conflict_count = 0;
                    context->max_lookahead_used = 0;
                }
            }
        }
    }
}

// ============================================================================
// Decision State Management
// ============================================================================

DecisionState* parse_state_get_decision_impl(ParseState* state, int decision_number, int alt_count) {
    if (!state || decision_number < 0) {
        return nullptr;
    }

    ParseStateConfig* config = parse_state_config(state);
    if (!config) return nullptr;

    // Expand the typed collection if needed.
    if (decision_number >= static_cast<int>(config->decisions.size())) {
        int new_capacity = static_cast<int>(config->decisions.size()) * 2;
        while (decision_number >= new_capacity) {
            new_capacity *= 2;
        }
        config->decisions.resize(static_cast<size_t>(new_capacity), nullptr);
    }

    // Get or create decision state
    if (!config->decisions[decision_number]) {
        config->decisions[decision_number] =
            decision_state_create(state->arena, decision_number, alt_count);
        if (!config->decisions[decision_number]) {
            return nullptr;
        }
        config->decision_count++;
    }

    return config->decisions[decision_number];
}

void parse_state_record_prediction_impl(ParseState* state, int decision_number, int alternative,
                                        int lookahead_used) {
    if (!state) {
        return;
    }
    (void)alternative;

    DecisionState* ds = parse_state_get_decision_impl(state, decision_number, 0);
    if (!ds) {
        return;
    }

    if (DecisionStateContext* context = ds->context) {
        context->prediction_count++;
        context->max_lookahead_used = std::max(lookahead_used, context->max_lookahead_used);
    }

    if (parse_state_config(state) && parse_state_config(state)->trace_predictions) {
        std::printf("PREDICT: decision %d -> alternative %d (lookahead %d)\n", decision_number,
                    alternative, lookahead_used);
    }
}

void parse_state_record_conflict_impl(ParseState* state, int decision_number) {
    if (!state) {
        return;
    }

    DecisionState* ds = parse_state_get_decision_impl(state, decision_number, 0);
    if (!ds) {
        return;
    }

    if (DecisionStateContext* context = ds->context) {
        context->conflict_count++;
    }

    if (parse_state_config(state) && parse_state_config(state)->trace_predictions) {
        std::printf("CONFLICT: decision %d\n", decision_number);
    }
}

// ============================================================================
// Recursion Tracking
// ============================================================================

bool parse_state_enter_rule_impl(ParseState* state) {
    if (!state) {
        return false;
    }

    ParseStateConfig* config = parse_state_config(state);
    if (!config) return false;
    config->recursion_depth++;

    return config->max_recursion_depth <= 0 || config->recursion_depth <= config->max_recursion_depth;
}

void parse_state_exit_rule_impl(ParseState* state) {
    if (!state) {
        return;
    }
    if (ParseStateConfig* config = parse_state_config(state); config && config->recursion_depth > 0) {
        config->recursion_depth--;
    }
}

int parse_state_recursion_depth_impl(const ParseState* state) {
    const ParseStateConfig* config = parse_state_config(state);
    return config ? config->recursion_depth : 0;
}

void parse_state_set_max_recursion_impl(ParseState* state, int max_depth) {
    if (state) {
        if (ParseStateConfig* config = parse_state_config(state)) config->max_recursion_depth = max_depth;
    }
}

int parse_state_max_recursion_impl(const ParseState* state) {
    const ParseStateConfig* config = parse_state_config(state);
    return config ? config->max_recursion_depth : 0;
}

// ============================================================================
// Flags and Options
// ============================================================================

void parse_state_enable_memoization_impl(ParseState* state, bool enable) {
    if (state) {
        if (ParseStateConfig* config = parse_state_config(state)) config->enable_memoization = enable;
    }
}

void parse_state_enable_prediction_cache_impl(ParseState* state, bool enable) {
    if (state) {
        if (ParseStateConfig* config = parse_state_config(state)) config->enable_prediction_cache = enable;
    }
}

void parse_state_enable_trace_impl(ParseState* state, bool enable) {
    if (state) {
        if (ParseStateConfig* config = parse_state_config(state)) config->trace_predictions = enable;
    }
}

bool parse_state_memoization_enabled_impl(const ParseState* state) {
    const ParseStateConfig* config = parse_state_config(state);
    return config ? config->enable_memoization : false;
}

// ============================================================================
// Statistics
// ============================================================================

void parse_state_print_stats_impl(const ParseState* state) {
    if (!state) {
        std::printf("NULL ParseState\n");
        return;
    }

    std::printf("Parse State Statistics:\n");
    const ParseStateConfig* config = parse_state_config(state);
    std::printf("  Recursion depth: %d (max: %d)\n", config ? config->recursion_depth : 0,
                config ? config->max_recursion_depth : 0);
    std::printf("  Decisions: %d\n", config ? config->decision_count : 0);

    if (state->memo) {
        std::printf("\n");
        memo_print_stats(state->memo);
    }

    std::printf("\nDecision Statistics:\n");
    size_t total_predictions = 0;
    size_t total_conflicts = 0;
    int max_lookahead = 0;

    if (config) {
        for (DecisionState const* ds : config->decisions) {
            DecisionStateContext const* context = ds ? ds->context : nullptr;
            if (!context || context->prediction_count == 0) {
                continue;
            }

            std::printf("  Decision %d:\n", decision_number_impl(ds));
            std::printf("    Alternatives: %d\n", decision_alternative_count_impl(ds));
            std::printf("    Predictions:  %zu\n", context->prediction_count);
            std::printf("    Conflicts:    %zu\n", context->conflict_count);
            std::printf("    Max LA:       %d\n", context->max_lookahead_used);
            total_predictions += context->prediction_count;
            total_conflicts += context->conflict_count;
            max_lookahead = std::max(context->max_lookahead_used, max_lookahead);
        }
    }

    std::printf("\nTotals:\n");
    std::printf("  Predictions: %zu\n", total_predictions);
    std::printf("  Conflicts:   %zu\n", total_conflicts);
    std::printf("  Max LA:      %d\n", max_lookahead);
}

size_t parse_state_total_predictions_impl(const ParseState* state) {
    if (!state) {
        return 0;
    }
    size_t total = 0;
    const ParseStateConfig* config = parse_state_config(state);
    if (config) {
        for (DecisionState const* decision : config->decisions) {
            if (decision && decision->context) {
                total += decision->context->prediction_count;
            }
        }
    }
    return total;
}

size_t parse_state_total_conflicts_impl(const ParseState* state) {
    if (!state) {
        return 0;
    }
    size_t total = 0;
    const ParseStateConfig* config = parse_state_config(state);
    if (config) {
        for (DecisionState const* decision : config->decisions) {
            if (decision && decision->context) {
                total += decision->context->conflict_count;
            }
        }
    }
    return total;
}

int parse_state_max_lookahead_impl(const ParseState* state) {
    if (!state) {
        return 0;
    }
    int max = 0;
    const ParseStateConfig* config = parse_state_config(state);
    if (config) {
        for (DecisionState const* decision : config->decisions) {
            if (decision && decision->context && decision->context->max_lookahead_used > max) {
                max = decision->context->max_lookahead_used;
            }
        }
    }
    return max;
}

size_t decision_prediction_count_impl(const DecisionState* decision) {
    return decision && decision->context ? decision->context->prediction_count : 0;
}

size_t decision_conflict_count_impl(const DecisionState* decision) {
    return decision && decision->context ? decision->context->conflict_count : 0;
}

int decision_max_lookahead_impl(const DecisionState* decision) {
    return decision && decision->context ? decision->context->max_lookahead_used : 0;
}

}  // namespace vj::parser
