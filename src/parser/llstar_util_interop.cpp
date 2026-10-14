#include "vj/llstar_parser.hpp"
#include "vj/llstar_view.hpp"
#include "vj/parser/llstar_util_impl.hpp"

Token* llstar_get_token_from_history(LLStarParser* parser, int index) {
    return vj::parser::llstar_get_token_from_history_impl(parser, index);
}
void llstar_clear_token_history(LLStarParser* parser) {
    vj::parser::llstar_clear_token_history_impl(parser);
}
int llstar_get_token_history_size(LLStarParser* parser) {
    return vj::parser::llstar_get_token_history_size_impl(parser);
}
bool llstar_match(LLStarParser* parser, VJTokenType expected) {
    return vj::parser::llstar_match_impl(parser, vj::parser::parser_token_kind(expected));
}
bool llstar_match(LLStarParser* parser, vj::parser::ParserTokenKind expected) {
    return vj::parser::llstar_match_impl(parser, expected);
}
bool llstar_match_text(LLStarParser* parser, VJTokenType type, const char* text) {
    return vj::parser::llstar_match_text_impl(parser, vj::parser::parser_token_kind(type), text);
}
bool llstar_match_text(LLStarParser* parser, vj::parser::ParserTokenKind type,
                       const char* text) {
    return vj::parser::llstar_match_text_impl(parser, type, text);
}
void llstar_consume(LLStarParser* parser) { vj::parser::llstar_consume_impl(parser); }
Token* llstar_current_token(LLStarParser* parser) {
    return vj::parser::llstar_current_token_impl(parser);
}
Token* llstar_lookahead(LLStarParser* parser, int k) {
    return vj::parser::llstar_lookahead_impl(parser, k);
}
vj::parser::ParserTokenView llstar_current_token_view(LLStarParser* parser) {
    return vj::parser::ParserTokenView::from(
        vj::parser::llstar_current_token_impl(parser));
}
vj::parser::ParserTokenView llstar_lookahead_view(LLStarParser* parser, int k) {
    return vj::parser::ParserTokenView::from(
        vj::parser::llstar_lookahead_impl(parser, k));
}
vj::parser::ParserTokenView llstar_history_token_view(LLStarParser* parser, int index) {
    return vj::parser::ParserTokenView::from(
        vj::parser::llstar_get_token_from_history_impl(parser, index));
}
vj::parser::ParserTokenLocation llstar_error_location_view(LLStarParser* parser) {
    return vj::parser::llstar_error_location_impl(parser);
}
std::string_view llstar_error_lexeme_view(LLStarParser* parser) {
    const char* lexeme = vj::parser::llstar_error_lexeme_impl(parser);
    const size_t length = vj::parser::llstar_error_lexeme_length_impl(parser);
    return lexeme ? std::string_view(lexeme, length) : std::string_view{};
}
void llstar_error(LLStarParser* parser, const char* message) {
    vj::parser::llstar_error_impl(parser, message);
}
void llstar_error_expected(LLStarParser* parser, VJTokenType expected) {
    vj::parser::llstar_error_expected_impl(parser, vj::parser::parser_token_kind(expected));
}
void llstar_error_expected(LLStarParser* parser, vj::parser::ParserTokenKind expected) {
    vj::parser::llstar_error_expected_impl(parser, expected);
}
bool llstar_recover(LLStarParser* parser) { return vj::parser::llstar_recover_impl(parser); }
bool llstar_has_errors(LLStarParser* parser) {
    return vj::parser::llstar_has_errors_impl(parser);
}
int llstar_error_count(LLStarParser* parser) {
    return vj::parser::llstar_error_count_impl(parser);
}
const char* llstar_error_message(LLStarParser* parser) {
    return vj::parser::llstar_error_message_impl(parser);
}
const char* llstar_error_lexeme(LLStarParser* parser) {
    return vj::parser::llstar_error_lexeme_impl(parser);
}
size_t llstar_error_lexeme_length(LLStarParser* parser) {
    return vj::parser::llstar_error_lexeme_length_impl(parser);
}
Location llstar_error_location(LLStarParser* parser) {
    vj::parser::ParserTokenLocation const location =
        vj::parser::llstar_error_location_impl(parser);
    return Location{location.line, location.column, location.offset};
}
bool llstar_memo_lookup(LLStarParser* parser, int rule_id, size_t position, ASTNode** result) {
    return vj::parser::llstar_memo_lookup_impl(parser, rule_id, position, result);
}
void llstar_memo_store(LLStarParser* parser, int rule_id, size_t start_pos, size_t end_pos,
                       ASTNode* result) {
    vj::parser::llstar_memo_store_impl(parser, rule_id, start_pos, end_pos, result);
}
void llstar_set_trace(LLStarParser* parser, bool enable) {
    vj::parser::llstar_set_trace_impl(parser, enable);
}
void llstar_set_recovery(LLStarParser* parser, bool enable) {
    vj::parser::llstar_set_recovery_impl(parser, enable);
}
#ifdef VJ_ENABLE_PARSER_STATS
void llstar_get_statistics(LLStarParser* parser, size_t* memo_hits, size_t* backtracks,
                           int* max_lookahead) {
    vj::parser::llstar_get_statistics_impl(parser, memo_hits, backtracks, max_lookahead);
}
#endif
void llstar_reset(LLStarParser* parser) { vj::parser::llstar_reset_impl(parser); }
DFACache* dfa_cache_create(Arena* arena, int capacity) {
    return vj::parser::dfa_cache_create_impl(arena, capacity);
}
DFACacheEntry* dfa_cache_lookup(DFACache* cache, int rule_id) {
    return vj::parser::dfa_cache_lookup_impl(cache, rule_id);
}
bool dfa_cache_add(DFACache* cache, int rule_id, int* ll1_table, int entry_count) {
    return vj::parser::dfa_cache_add_impl(cache, rule_id, ll1_table, entry_count);
}
void llstar_get_dfa_cache_stats(LLStarParser* parser, size_t* hits, size_t* misses) {
    vj::parser::llstar_get_dfa_cache_stats_impl(parser, hits, misses);
}
