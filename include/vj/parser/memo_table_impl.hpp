#pragma once

#include "vj/ast.hpp"
#include "vj/memo_table.hpp"

namespace vj::parser {

unsigned long memo_compute_key_impl(int rule_id, size_t start_idx);
bool memo_keys_equal_impl(int rule_id1, size_t start_idx1, int rule_id2, size_t start_idx2);
MemoTable* memo_table_create_impl(Arena* arena);
bool memo_table_init_impl(MemoTable* table, Arena* arena);
void memo_table_destroy_impl(MemoTable* table);
MemoEntry* memo_lookup_impl(MemoTable* table, int rule_id, size_t start_idx);
bool memo_store_impl(MemoTable* table, int rule_id, size_t start_idx,
                     int alt, size_t end_idx, bool failed);
bool memo_store_with_result_impl(MemoTable* table, int rule_id, size_t start_idx,
                                 int alt, size_t end_idx, bool failed, ::ASTNode* result);
void memo_clear_impl(MemoTable* table);
void memo_set_token_count_impl(MemoTable* table, size_t token_count);
double memo_hit_rate_impl(const MemoTable* table);
size_t memo_entry_count_impl(const MemoTable* table);
void memo_get_stats_impl(const MemoTable* table, size_t* hits, size_t* misses, size_t* stores);
size_t memo_hit_count_impl(const MemoTable* table);
size_t memo_miss_count_impl(const MemoTable* table);
size_t memo_store_count_impl(const MemoTable* table);
void memo_print_stats_impl(const MemoTable* table);

}  // namespace vj::parser
