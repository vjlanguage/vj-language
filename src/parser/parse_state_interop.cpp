#include "vj/parser/parse_state_impl.hpp"

ParseState* parse_state_create(TokenStream* stream, Arena* arena) {
    return vj::parser::parse_state_create_impl(stream, arena);
}

bool parse_state_init(ParseState* state, TokenStream* stream, Arena* arena) {
    return vj::parser::parse_state_init_impl(state, stream, arena);
}

void parse_state_destroy(ParseState* state) {
    vj::parser::parse_state_destroy_impl(state);
}

void parse_state_reset(ParseState* state) {
    vj::parser::parse_state_reset_impl(state);
}

DecisionState* parse_state_get_decision(ParseState* state, int decision_number, int alt_count) {
    return vj::parser::parse_state_get_decision_impl(state, decision_number, alt_count);
}

void parse_state_record_prediction(ParseState* state, int decision_number, int alternative,
                                   int lookahead_used) {
    vj::parser::parse_state_record_prediction_impl(state, decision_number, alternative,
                                                   lookahead_used);
}

void parse_state_record_conflict(ParseState* state, int decision_number) {
    vj::parser::parse_state_record_conflict_impl(state, decision_number);
}

bool parse_state_enter_rule(ParseState* state) {
    return vj::parser::parse_state_enter_rule_impl(state);
}

void parse_state_exit_rule(ParseState* state) {
    vj::parser::parse_state_exit_rule_impl(state);
}

int parse_state_recursion_depth(const ParseState* state) {
    return vj::parser::parse_state_recursion_depth_impl(state);
}

void parse_state_set_max_recursion(ParseState* state, int max_depth) {
    vj::parser::parse_state_set_max_recursion_impl(state, max_depth);
}

void parse_state_enable_memoization(ParseState* state, bool enable) {
    vj::parser::parse_state_enable_memoization_impl(state, enable);
}

void parse_state_enable_prediction_cache(ParseState* state, bool enable) {
    vj::parser::parse_state_enable_prediction_cache_impl(state, enable);
}

void parse_state_enable_trace(ParseState* state, bool enable) {
    vj::parser::parse_state_enable_trace_impl(state, enable);
}

bool parse_state_memoization_enabled(const ParseState* state) {
    return vj::parser::parse_state_memoization_enabled_impl(state);
}

void parse_state_print_stats(const ParseState* state) {
    vj::parser::parse_state_print_stats_impl(state);
}

size_t parse_state_total_predictions(const ParseState* state) {
    return vj::parser::parse_state_total_predictions_impl(state);
}

size_t parse_state_total_conflicts(const ParseState* state) {
    return vj::parser::parse_state_total_conflicts_impl(state);
}

int parse_state_max_lookahead(const ParseState* state) {
    return vj::parser::parse_state_max_lookahead_impl(state);
}
