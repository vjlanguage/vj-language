#include "vj/parser/memo_table_impl.hpp"

unsigned long memo_compute_key(int rule_id, size_t start_idx) {
    return vj::parser::memo_compute_key_impl(rule_id, start_idx);
}

bool memo_keys_equal(int rule_id1, size_t start_idx1, int rule_id2, size_t start_idx2) {
    return vj::parser::memo_keys_equal_impl(rule_id1, start_idx1, rule_id2, start_idx2);
}

MemoTable* memo_table_create(Arena* arena) {
    return vj::parser::memo_table_create_impl(arena);
}

bool memo_table_init(MemoTable* table, Arena* arena) {
    return vj::parser::memo_table_init_impl(table, arena);
}

void memo_table_destroy(MemoTable* table) {
    vj::parser::memo_table_destroy_impl(table);
}

MemoEntry* memo_lookup(MemoTable* table, int rule_id, size_t start_idx) {
    return vj::parser::memo_lookup_impl(table, rule_id, start_idx);
}

bool memo_store(MemoTable* table, int rule_id, size_t start_idx,
                int alt, size_t end_idx, bool failed) {
    return vj::parser::memo_store_impl(table, rule_id, start_idx, alt, end_idx, failed);
}

bool memo_store_with_result(MemoTable* table, int rule_id, size_t start_idx,
                            int alt, size_t end_idx, bool failed, void* result) {
    return vj::parser::memo_store_with_result_impl(
        table, rule_id, start_idx, alt, end_idx, failed, static_cast<ASTNode*>(result));
}

void memo_clear(MemoTable* table) {
    vj::parser::memo_clear_impl(table);
}

void memo_set_token_count(MemoTable* table, size_t token_count) {
    vj::parser::memo_set_token_count_impl(table, token_count);
}

double memo_hit_rate(const MemoTable* table) {
    return vj::parser::memo_hit_rate_impl(table);
}

size_t memo_entry_count(const MemoTable* table) {
    return vj::parser::memo_entry_count_impl(table);
}

void memo_get_stats(const MemoTable* table, size_t* hits, size_t* misses, size_t* stores) {
    vj::parser::memo_get_stats_impl(table, hits, misses, stores);
}

void memo_print_stats(const MemoTable* table) {
    vj::parser::memo_print_stats_impl(table);
}
