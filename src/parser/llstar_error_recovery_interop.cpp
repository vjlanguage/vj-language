#include "vj/llstar_parser.hpp"
#include "vj/parser/llstar_error_recovery_impl.hpp"

void llstar_init_sync_sets(Arena* arena) {
    vj::parser::llstar_init_sync_sets_impl(arena);
}
bool llstar_panic_mode_recovery(LLStarParser* parser, void* sync_set_ptr,
                                int max_skip) {
    return vj::parser::llstar_panic_mode_recovery_impl(
        parser, static_cast<vj::parser::SyncSet*>(sync_set_ptr), max_skip);
}
bool llstar_recover_statement(LLStarParser* parser) {
    return vj::parser::llstar_recover_statement_impl(parser);
}
bool llstar_recover_declaration(LLStarParser* parser) {
    return vj::parser::llstar_recover_declaration_impl(parser);
}
bool llstar_recover_expression(LLStarParser* parser) {
    return vj::parser::llstar_recover_expression_impl(parser);
}
bool llstar_recover_block(LLStarParser* parser) {
    return vj::parser::llstar_recover_block_impl(parser);
}
const char* llstar_get_error_suggestion(const char* error_msg) {
    return vj::parser::llstar_get_error_suggestion_impl(error_msg);
}
void llstar_format_error_with_suggestion(char* buf, size_t buf_size,
                                         const char* error_msg, int line,
                                         int column) {
    vj::parser::llstar_format_error_with_suggestion_impl(buf, buf_size, error_msg,
                                                         line, column);
}
void llstar_reset_recovery_stats(void) {
    vj::parser::llstar_reset_recovery_stats_impl();
}
void llstar_record_recovery(bool success, int tokens_skipped) {
    vj::parser::llstar_record_recovery_impl(success, tokens_skipped);
}
void llstar_get_recovery_stats(int* total, int* recovered, int* unrecovered,
                               int* skipped) {
    vj::parser::llstar_get_recovery_stats_impl(total, recovered, unrecovered, skipped);
}
void llstar_print_recovery_stats(void) {
    vj::parser::llstar_print_recovery_stats_impl();
}
