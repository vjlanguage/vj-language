#pragma once

#include "vj/parse_state.hpp"

namespace vj::parser {

bool decision_state_init_impl(DecisionState* decision, int decision_number,
                              int alternative_count, int rule_id) noexcept;
void decision_state_destroy_impl(DecisionState* decision) noexcept;
int decision_number_impl(const DecisionState* decision) noexcept;
int decision_alternative_count_impl(const DecisionState* decision) noexcept;
int decision_rule_id_impl(const DecisionState* decision) noexcept;

ParseState* parse_state_create_impl(TokenStream* stream, Arena* arena);
bool parse_state_init_impl(ParseState* state, TokenStream* stream, Arena* arena);
void parse_state_destroy_impl(ParseState* state);
void parse_state_reset_impl(ParseState* state);
DecisionState* parse_state_get_decision_impl(ParseState* state, int decision_number,
                                             int alt_count);
size_t decision_prediction_count_impl(const DecisionState* decision);
size_t decision_conflict_count_impl(const DecisionState* decision);
int decision_max_lookahead_impl(const DecisionState* decision);
void parse_state_record_prediction_impl(ParseState* state, int decision_number,
                                        int alternative, int lookahead_used);
void parse_state_record_conflict_impl(ParseState* state, int decision_number);
bool parse_state_enter_rule_impl(ParseState* state);
void parse_state_exit_rule_impl(ParseState* state);
int parse_state_recursion_depth_impl(const ParseState* state);
void parse_state_set_max_recursion_impl(ParseState* state, int max_depth);
int parse_state_max_recursion_impl(const ParseState* state);
void parse_state_enable_memoization_impl(ParseState* state, bool enable);
void parse_state_enable_prediction_cache_impl(ParseState* state, bool enable);
void parse_state_enable_trace_impl(ParseState* state, bool enable);
bool parse_state_memoization_enabled_impl(const ParseState* state);
void parse_state_print_stats_impl(const ParseState* state);
size_t parse_state_total_predictions_impl(const ParseState* state);
size_t parse_state_total_conflicts_impl(const ParseState* state);
int parse_state_max_lookahead_impl(const ParseState* state);

}  // namespace vj::parser
