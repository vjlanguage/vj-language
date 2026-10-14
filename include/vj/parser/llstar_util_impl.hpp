#pragma once

#include "vj/llstar_parser.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

Token* llstar_get_token_from_history_impl(LLStarParser* parser, int index);
void llstar_clear_token_history_impl(LLStarParser* parser);
int llstar_get_token_history_size_impl(LLStarParser* parser);
bool llstar_match_impl(LLStarParser* parser, ParserTokenKind expected);
bool llstar_match_text_impl(LLStarParser* parser, ParserTokenKind type, const char* text);
void llstar_consume_impl(LLStarParser* parser);
Token* llstar_current_token_impl(LLStarParser* parser);
Token* llstar_lookahead_impl(LLStarParser* parser, int k);
void llstar_error_impl(LLStarParser* parser, const char* message);
void llstar_error_expected_impl(LLStarParser* parser, ParserTokenKind expected);
bool llstar_recover_impl(LLStarParser* parser);
bool llstar_has_errors_impl(LLStarParser* parser);
int llstar_error_count_impl(LLStarParser* parser);
const char* llstar_error_message_impl(LLStarParser* parser);
const char* llstar_error_lexeme_impl(LLStarParser* parser);
size_t llstar_error_lexeme_length_impl(LLStarParser* parser);
ParserTokenLocation llstar_error_location_impl(LLStarParser* parser);
bool llstar_memo_lookup_impl(LLStarParser* parser, int rule_id, size_t position,
                             ASTNode** result);
void llstar_memo_store_impl(LLStarParser* parser, int rule_id, size_t start_pos,
                            size_t end_pos, ASTNode* result);
void llstar_set_trace_impl(LLStarParser* parser, bool enable);
bool llstar_trace_enabled_impl(const LLStarParser* parser);
void llstar_set_recovery_impl(LLStarParser* parser, bool enable);
bool llstar_recovery_enabled_impl(const LLStarParser* parser);
void llstar_set_speculating_impl(LLStarParser* parser, bool enable);
bool llstar_speculating_impl(const LLStarParser* parser);
void llstar_get_statistics_impl(LLStarParser* parser, size_t* memo_hits, size_t* backtracks,
                                int* max_lookahead);
void llstar_reset_impl(LLStarParser* parser);
DFACache* dfa_cache_create_impl(Arena* arena, int capacity);
DFACacheEntry* dfa_cache_lookup_impl(DFACache* cache, int rule_id);
bool dfa_cache_add_impl(DFACache* cache, int rule_id, int* ll1_table, int entry_count);
void llstar_get_dfa_cache_stats_impl(LLStarParser* parser, size_t* hits, size_t* misses);
bool llstar_var_decl_saw_mut_impl(const LLStarParser* parser);
bool llstar_var_decl_has_type_annotation_impl(const LLStarParser* parser);
bool llstar_var_decl_has_initializer_impl(const LLStarParser* parser);
ASTTypeExpr* llstar_var_decl_type_expr_impl(const LLStarParser* parser);
int llstar_rule_stack_size_impl(const LLStarParser* parser);
int llstar_rule_stack_at_impl(const LLStarParser* parser, int index);

}  // namespace vj::parser
