/**
 * @file memo_table.cpp
 * @brief C++20 backend for memoization table (Phase 4 migration)
 *
 * Replaces the C implementation that allocated arena strings for every
 * lookup ("rule_id:start_idx" key + hashtable_get).
 *
 * Key improvement:
 *   - O(1) unordered_map lookup with a uint64_t composite key
 *   - Zero arena allocations on the hot lookup/store path
 *   - MemoEntry values are stored directly in the map (stable addresses)
 *
 * ABI strategy:
 *   - MemoTable struct layout is UNCHANGED (C header is the contract)
 *   - MemoTableImpl is heap-allocated (new/delete) and stored in the
 *     `entries` field of MemoTable, reinterpreted as HashTable*.
 *   - memo_table_destroy() MUST be called; it owns the delete.
 */

#include "vj/arena.hpp"
#include <new>
#include "vj/hashtable.hpp"
#include "vj/parser/memo_table_impl.hpp"

#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <cstdint>

struct MemoTableContext {
    size_t token_count;
    bool stats_enabled;
    size_t hit_count;
    size_t miss_count;
    size_t store_count;
};

namespace vj::parser {


// ============================================================================
// Impl structure (heap-allocated, pointer stored in MemoTable::entries)
// ============================================================================

struct MemoTableImpl {
    std::unordered_map<uint64_t, MemoEntry> map;
};

static inline MemoTableContext* context(MemoTable* t) {
    return t ? t->context : nullptr;
}

static inline const MemoTableContext* context(const MemoTable* t) {
    return t ? t->context : nullptr;
}

static inline MemoTableImpl* impl(MemoTable* t) {
    return reinterpret_cast<MemoTableImpl*>(t->entries);
}

// Composite key: upper 32 bits = rule_id, lower 32 bits = start_idx
// (start_idx > UINT32_MAX is pathologically large; fits virtually all inputs)
static inline uint64_t make_key(int rule_id, size_t start_idx) noexcept {
    return ((uint64_t)(uint32_t)rule_id << 32) | (uint64_t)(uint32_t)start_idx;
}

// ============================================================================
// Public C API — implementation
// ============================================================================

unsigned long memo_compute_key_impl(int rule_id, size_t start_idx) {
    // Expose the same composite key formula as a C-visible helper
    return (unsigned long)make_key(rule_id, start_idx);
}

bool memo_keys_equal_impl(int rule_id1, size_t start_idx1, int rule_id2, size_t start_idx2) {
    return rule_id1 == rule_id2 && start_idx1 == start_idx2;
}

MemoTable* memo_table_create_impl(Arena* arena) {
    if (!arena) {
        return nullptr;
    }

    MemoTable* table = static_cast<MemoTable*>(arena_alloc(arena, sizeof(MemoTable)));
    if (!table) {
        return nullptr;
    }

    if (!memo_table_init_impl(table, arena)) {
        return nullptr;
    }

    return table;
}

bool memo_table_init_impl(MemoTable* table, Arena* arena) {
    if (!table || !arena) {
        return false;
    }

    table->arena = arena;
    table->context = static_cast<MemoTableContext*>(arena_alloc(arena, sizeof(MemoTableContext)));
    if (!table->context) return false;
    table->context->token_count = 0;
    table->context->stats_enabled = false;
    table->context->hit_count = 0;
    table->context->miss_count = 0;
    table->context->store_count = 0;

    // Heap-allocate the impl; pointer stored in the entries field.
    MemoTableImpl* im = new (std::nothrow) MemoTableImpl();
    if (!im) {
        table->entries = nullptr;
        return false;
    }
    im->map.reserve(128);  // pre-size for typical parse

    table->entries = reinterpret_cast<HashTable*>(im);
    return true;
}

void memo_table_destroy_impl(MemoTable* table) {
    if (!table) {
        return;
    }
    if (table->entries) {
        delete impl(table);
        table->entries = nullptr;
    }
}

MemoEntry* memo_lookup_impl(MemoTable* table, int rule_id, size_t start_idx) {
    if (!table || !table->entries) {
        return nullptr;
    }

    MemoTableImpl* im = impl(table);
    uint64_t const key = make_key(rule_id, start_idx);

    auto it = im->map.find(key);

    if (context(table)->stats_enabled) {
        if (it != im->map.end()) {
            context(table)->hit_count++;
        } else {
            context(table)->miss_count++;
        }
    }

    return (it != im->map.end()) ? &it->second : nullptr;
}

bool memo_store_impl(MemoTable* table, int rule_id, size_t start_idx, int alt, size_t end_idx,
                     bool failed) {
    return memo_store_with_result_impl(table, rule_id, start_idx, alt, end_idx, failed, nullptr);
}

bool memo_store_with_result_impl(MemoTable* table, int rule_id, size_t start_idx, int alt,
                                 size_t end_idx, bool failed, ::ASTNode* result) {
    if (!table || !table->entries) {
        return false;
    }

    MemoTableImpl* im = impl(table);
    uint64_t const key = make_key(rule_id, start_idx);

    MemoEntry entry{};
    entry.rule_id = rule_id;
    entry.start_index = start_idx;
    entry.alt_taken = alt;
    entry.end_index = end_idx;
    entry.failed = failed;
    entry.result = result;

    im->map.insert_or_assign(key, entry);

    if (context(table)->stats_enabled) {
        context(table)->store_count++;
    }

    return true;
}

void memo_clear_impl(MemoTable* table) {
    if (!table || !table->entries) {
        return;
    }

    impl(table)->map.clear();
    context(table)->hit_count = 0;
    context(table)->miss_count = 0;
    context(table)->store_count = 0;
}

void memo_set_token_count_impl(MemoTable* table, size_t token_count) {
    if (!table) {
        return;
    }

    if (!context(table)) return;
    context(table)->token_count = token_count;
    context(table)->stats_enabled = (token_count >= MEMO_STATS_MIN_TOKENS);

#ifdef VJ_DEBUG_MEMO
    if (context(table)->stats_enabled) {
        fprintf(stderr, "[MEMO] Stats enabled: %zu tokens >= %d threshold\n", token_count,
                MEMO_STATS_MIN_TOKENS);
    } else {
        fprintf(stderr, "[MEMO] Stats disabled: %zu tokens < %d threshold\n", token_count,
                MEMO_STATS_MIN_TOKENS);
    }
#endif
}

double memo_hit_rate_impl(const MemoTable* table) {
    if (!table) {
        return 0.0;
    }
    size_t const total = context(table)->hit_count + context(table)->miss_count;
    if (total == 0) {
        return 0.0;
    }
    return (double)context(table)->hit_count / (double)total;
}

size_t memo_entry_count_impl(const MemoTable* table) {
    if (!table || !table->entries) {
        return 0;
    }
    return impl(const_cast<MemoTable*>(table))->map.size();
}

void memo_get_stats_impl(const MemoTable* table, size_t* hits, size_t* misses, size_t* stores) {
    if (!table) {
        if (hits) {
            *hits = 0;
        }
        if (misses) {
            *misses = 0;
        }
        if (stores) {
            *stores = 0;
        }
        return;
    }
    if (hits) {
        *hits = context(table)->hit_count;
    }
    if (misses) {
        *misses = context(table)->miss_count;
    }
    if (stores) {
        *stores = context(table)->store_count;
    }
}

size_t memo_hit_count_impl(const MemoTable* table) {
    return context(table) ? context(table)->hit_count : 0;
}

size_t memo_miss_count_impl(const MemoTable* table) {
    return context(table) ? context(table)->miss_count : 0;
}

size_t memo_store_count_impl(const MemoTable* table) {
    return context(table) ? context(table)->store_count : 0;
}

void memo_print_stats_impl(const MemoTable* table) {
    if (!table) {
        printf("NULL MemoTable\n");
        return;
    }

    size_t const total = context(table)->hit_count + context(table)->miss_count;
    double const hit_rate = memo_hit_rate_impl(table);

    printf("Memoization Statistics:\n");
    printf("  Entries:    %zu\n", memo_entry_count_impl(table));
    printf("  Stored:     %zu\n", context(table)->store_count);
    printf("  Hits:       %zu\n", context(table)->hit_count);
    printf("  Misses:     %zu\n", context(table)->miss_count);
    printf("  Total:      %zu\n", total);
    printf("  Hit rate:   %.2f%%\n", hit_rate * 100.0);
}

}  // namespace vj::parser
