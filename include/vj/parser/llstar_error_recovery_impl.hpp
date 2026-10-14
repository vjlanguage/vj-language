#pragma once

#include "vj/llstar_parser.hpp"

namespace vj::parser {

struct SyncSet;

void llstar_init_sync_sets_impl(Arena* arena);
bool llstar_panic_mode_recovery_impl(LLStarParser* parser, SyncSet* sync_set,
                                     int max_skip);
bool llstar_recover_statement_impl(LLStarParser* parser);
bool llstar_recover_declaration_impl(LLStarParser* parser);
bool llstar_recover_expression_impl(LLStarParser* parser);
bool llstar_recover_block_impl(LLStarParser* parser);
const char* llstar_get_error_suggestion_impl(const char* error_msg);
void llstar_format_error_with_suggestion_impl(char* buf, size_t buf_size,
                                              const char* error_msg, int line,
                                              int column);
void llstar_reset_recovery_stats_impl(void);
void llstar_record_recovery_impl(bool success, int tokens_skipped);
void llstar_get_recovery_stats_impl(int* total, int* recovered, int* unrecovered,
                                    int* skipped);
void llstar_print_recovery_stats_impl(void);

}  // namespace vj::parser
