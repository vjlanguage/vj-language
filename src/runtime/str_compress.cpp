/**
 * @file str_compress.cpp
 * @brief String Compression Implementation
 */

#include "vj/runtime/str_compress_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cstdio>

#include "vj/str_compress.hpp"

namespace vj::runtime::detail {

// Public functions use the C ABI; retain explicit internal linkage for the
// rope/dedup implementation helpers.
// NOLINTBEGIN(misc-use-anonymous-namespace)


// Forward declarations for internal cross-calls
VjRLEString* rle_encode_state(const char* src, size_t len);
char* rle_decode_state(const VjRLEString* rle, size_t* out_len);
int rle_char_at_state(const VjRLEString* rle, size_t pos);
void rle_destroy_state(VjRLEString* rle);
VjRope* rope_create_state(const char* str, size_t len);
VjRope* rope_create_empty_state(void);
VjRope* rope_concat_state(VjRope* left, VjRope* right);
VjRope* rope_append_state(VjRope* rope, const char* str, size_t len);
char* rope_to_string_state(const VjRope* rope, size_t* out_len);
void rope_destroy_state(VjRope* rope);
int rope_char_at_state(const VjRope* rope, size_t pos);
VjCompressedString* cstr_create_state(const char* str, size_t len);
VjCompressedString* cstr_create_with_method_state(const char* str, size_t len, VjStrCompressMethod method);
const char* cstr_data_state(const VjCompressedString* cstr, size_t* out_len);

// ============================================================================
// RLE Implementation
// ============================================================================

VjRLEString* rle_encode_state(const char* src, size_t len) {
    if (!src || len == 0) return nullptr;
    if (len > SIZE_MAX / 2) return nullptr;
    
    VjRLEString* rle = static_cast<VjRLEString*>(vj_heap_calloc(1, sizeof(VjRLEString)));
    if (!rle) return nullptr;
    
    // Worst case: every char is unique, so 2 bytes per char
    rle->capacity = len * 2;
    rle->data = static_cast<decltype(rle->data)>(vj_heap_alloc(rle->capacity));
    if (!rle->data) {
        vj_heap_free(rle);
        return nullptr;
    }
    
    rle->decoded_len = len;
    rle->size = 0;
    
    size_t i = 0;
    while (i < len) {
        char const c = src[i];
        size_t run = 1;
        
        // Count run length
        while (i + run < len && src[i + run] == c && run < VJ_RLE_MAX_RUN) {
            run++;
        }
        
        if (run > 1) {
            // Store as run: [char, count]
            if (rle->size > rle->capacity - 2) {
                vj_heap_free(rle->data);
                vj_heap_free(rle);
                return nullptr;
            }
            rle->data[rle->size++] = (uint8_t)c;
            rle->data[rle->size++] = (uint8_t)run; // NOLINT(clang-analyzer-security.ArrayBound): size was checked against capacity - 2 immediately above.
        } else {
            // Single char: [char, 0] marker
            if (rle->size > rle->capacity - 2) {
                vj_heap_free(rle->data);
                vj_heap_free(rle);
                return nullptr;
            }
            rle->data[rle->size++] = (uint8_t)c;
            rle->data[rle->size++] = 0; // NOLINT(clang-analyzer-security.ArrayBound): size was checked against capacity - 2 immediately above.
        }
        
        i += run;
    }
    
    return rle;
}

char* rle_decode_state(const VjRLEString* rle, size_t* out_len) {
    if (!rle) return nullptr;
    
    char* result = static_cast<char*>(vj_heap_alloc(rle->decoded_len + 1));
    if (!result) return nullptr;
    
    size_t pos = 0;
    size_t i = 0;
    
    while (i < rle->size && pos < rle->decoded_len) {
        char const c = (char)rle->data[i++];
        uint8_t count = (i < rle->size) ? rle->data[i++] : 1;
        
        if (count == 0) count = 1;  // Single char marker
        
        for (uint8_t j = 0; j < count && pos < rle->decoded_len; j++) {
            result[pos++] = c; // NOLINT(clang-analyzer-security.ArrayBound): loop condition bounds pos by decoded_len.
        }
    }
    
    if (pos > rle->decoded_len) {
        vj_heap_free(result);
        return nullptr;
    }
    result[pos] = '\0'; // NOLINT(clang-analyzer-security.ArrayBound): result has decoded_len + 1 bytes.
    
    if (out_len) *out_len = pos;
    return result;
}

int rle_char_at_state(const VjRLEString* rle, size_t pos) {
    if (!rle || pos >= rle->decoded_len) return -1;
    
    size_t decoded_pos = 0;
    size_t i = 0;
    
    while (i < rle->size) {
        char const c = (char)rle->data[i++];
        uint8_t count = (i < rle->size) ? rle->data[i++] : 1;
        
        if (count == 0) count = 1;
        
        if (pos < decoded_pos + count) {
            return (unsigned char)c;
        }
        decoded_pos += count;
    }
    
    return -1;
}

float rle_ratio_state(const VjRLEString* rle) {
    if (!rle || rle->decoded_len == 0) {
        return 1.0F;
    }
    return (float)rle->size / (float)rle->decoded_len;
}

void rle_destroy_state(VjRLEString* rle) {
    if (!rle) return;
    vj_heap_free(rle->data);
    vj_heap_free(rle);
}

// ============================================================================
// Rope Implementation
// ============================================================================

static VjRopeNode* rope_node_create_leaf(const char* str, size_t len) {
    VjRopeNode* node = static_cast<VjRopeNode*>(vj_heap_calloc(1, sizeof(VjRopeNode)));
    if (!node) return nullptr;
    
    node->type = VJ_ROPE_LEAF;
    node->length = len;
    node->weight = len;
    
    node->data.leaf.capacity = len + 1;
    node->data.leaf.data = static_cast<char*>(vj_heap_alloc(node->data.leaf.capacity));
    if (!node->data.leaf.data) {
        vj_heap_free(node);
        return nullptr;
    }
    
    memcpy(node->data.leaf.data, str, len);
    node->data.leaf.data[len] = '\0';
    
    return node;
}

static VjRopeNode* rope_node_create_concat(VjRopeNode* left, VjRopeNode* right) {
    if (!left && !right) return nullptr;
    if (!left) return right;
    if (!right) return left;
    
    VjRopeNode* node = static_cast<VjRopeNode*>(vj_heap_calloc(1, sizeof(VjRopeNode)));
    if (!node) return nullptr;
    
    node->type = VJ_ROPE_CONCAT;
    node->length = left->length + right->length;
    node->weight = left->length;
    node->data.concat.left = left;
    node->data.concat.right = right;
    
    return node;
}

static void rope_node_destroy(VjRopeNode* node) {
    if (!node) return;
    
    if (node->type == VJ_ROPE_LEAF) {
        vj_heap_free(node->data.leaf.data);
    } else {
        rope_node_destroy(node->data.concat.left);
        rope_node_destroy(node->data.concat.right);
    }
    
    vj_heap_free(node);
}

static int rope_node_char_at(const VjRopeNode* node, size_t pos) {
    if (!node || pos >= node->length) return -1;
    
    if (node->type == VJ_ROPE_LEAF) {
        return (unsigned char)node->data.leaf.data[pos];
    }
    
    if (pos < node->weight) {
        return rope_node_char_at(node->data.concat.left, pos);
    }
    return rope_node_char_at(node->data.concat.right, pos - node->weight);
}

static void rope_node_flatten(const VjRopeNode* node, char* out, size_t* pos) {
    if (!node) return;
    
    if (node->type == VJ_ROPE_LEAF) {
        memcpy(out + *pos, node->data.leaf.data, node->length);
        *pos += node->length;
    } else {
        rope_node_flatten(node->data.concat.left, out, pos);
        rope_node_flatten(node->data.concat.right, out, pos);
    }
}

VjRope* rope_create_state(const char* str, size_t len) {
    VjRope* rope = static_cast<VjRope*>(vj_heap_calloc(1, sizeof(VjRope)));
    if (!rope) return nullptr;
    
    if (len > 0 && str) {
        rope->root = rope_node_create_leaf(str, len);
        if (!rope->root) {
            vj_heap_free(rope);
            return nullptr;
        }
        rope->length = len;
        rope->node_count = 1;
        rope->depth = 1;
    }
    
    return rope;
}

VjRope* rope_create_empty_state(void) {
    return rope_create_state(nullptr, 0);
}

VjRope* rope_concat_state(VjRope* left, VjRope* right) {
    if (!left && !right) return nullptr;
    if (!left) return right;
    if (!right) return left;
    
    VjRope* rope = static_cast<VjRope*>(vj_heap_calloc(1, sizeof(VjRope)));
    if (!rope) return nullptr;
    
    rope->root = rope_node_create_concat(left->root, right->root);
    if (!rope->root) {
        vj_heap_free(rope);
        return nullptr;
    }
    
    rope->length = left->length + right->length;
    rope->node_count = 1 + left->node_count + right->node_count;
    rope->depth = 1 + (left->depth > right->depth ? left->depth : right->depth);
    
    // Consume the input ropes (transfer ownership)
    left->root = nullptr;
    right->root = nullptr;
    vj_heap_free(left);
    vj_heap_free(right);
    
    return rope;
}

VjRope* rope_append_state(VjRope* rope, const char* str, size_t len) {
    if (!str || len == 0) return rope;
    
    VjRope* right = rope_create_state(str, len);
    if (!right) return rope;
    VjRope* combined = rope_concat_state(rope, right);
    if (!combined) {
        rope_destroy_state(right);
        return rope;
    }
    return combined;
}

VjRope* rope_substring_state(const VjRope* rope, size_t start, size_t len) {
    if (!rope || start >= rope->length) return rope_create_empty_state();
    
    if (start + len > rope->length) {
        len = rope->length - start;
    }
    
    // For simplicity, flatten and create new rope
    // A more efficient implementation would traverse the tree
    size_t full_len;
    char* str = rope_to_string_state(rope, &full_len);
    if (!str) return rope_create_empty_state();
    
    VjRope* result = rope_create_state(str + start, len);
    vj_heap_free(str);
    
    return result;
}

int rope_char_at_state(const VjRope* rope, size_t pos) {
    if (!rope) return -1;
    return rope_node_char_at(rope->root, pos);
}

char* rope_to_string_state(const VjRope* rope, size_t* out_len) {
    if (!rope || rope->length == 0) {
        if (out_len) *out_len = 0;
        char* empty = static_cast<char*>(vj_heap_alloc(1));
        if (empty) empty[0] = '\0';
        return empty;
    }
    
    char* result = static_cast<char*>(vj_heap_alloc(rope->length + 1));
    if (!result) return nullptr;
    
    size_t pos = 0;
    rope_node_flatten(rope->root, result, &pos);
    if (pos > rope->length) {
        vj_heap_free(result);
        return nullptr;
    }
    result[pos] = '\0'; // NOLINT(clang-analyzer-security.ArrayBound): flatten output is checked against rope length above.
    
    if (out_len) *out_len = pos;
    return result;
}

void rope_rebalance_state(VjRope* rope) {
    if (!rope || !rope->root) return;
    
    // Simple rebalancing: flatten and rebuild
    // A more sophisticated implementation would use AVL or weight-balanced trees
    if (rope->depth > 32) {  // Threshold for rebalancing
        size_t len;
        char* str = rope_to_string_state(rope, &len);
        if (!str) return;
        
        rope_node_destroy(rope->root);
        rope->root = rope_node_create_leaf(str, len);
        rope->node_count = 1;
        rope->depth = 1;
        
        vj_heap_free(str);
    }
}

void rope_destroy_state(VjRope* rope) {
    if (!rope) return;
    rope_node_destroy(rope->root);
    vj_heap_free(rope);
}

// ============================================================================
// String Deduplication
// ============================================================================

struct VjDedupEntry {
    char* data;
    size_t length;
    uint32_t hash;
    size_t ref_count;
    struct VjDedupEntry* next;
};

struct StringDedupState {
    VjDedupEntry** buckets;
    size_t bucket_count;
    size_t entry_count;
    size_t total_adds;
    size_t bytes_saved;
};

static uint32_t dedup_hash(const char* str, size_t len) {
    // FNV-1a hash
    uint32_t hash = 2166136261U;
    for (size_t i = 0; i < len; i++) {
        hash ^= (unsigned char)str[i];
        hash *= 16777619U;
    }
    return hash;
}

StringDedupState* dedup_create_state(size_t initial_capacity) {
    StringDedupState* dedup = static_cast<StringDedupState*>(vj_heap_calloc(1, sizeof(StringDedupState)));
    if (!dedup) return nullptr;

    initial_capacity = std::max<size_t>(initial_capacity, 16);

    dedup->bucket_count = initial_capacity;
    dedup->buckets = static_cast<decltype(dedup->buckets)>(vj_heap_calloc(initial_capacity, sizeof(VjDedupEntry*)));
    if (!dedup->buckets) {
        vj_heap_free(dedup);
        return nullptr;
    }
    
    return dedup;
}

const char* dedup_string_state(StringDedupState* dedup, const char* str, size_t len) {
    if (!dedup || !str) return str;
    
    dedup->total_adds++;

    uint32_t const hash = dedup_hash(str, len);
    size_t const bucket = hash % dedup->bucket_count;

    // Look for existing entry
    for (VjDedupEntry* entry = dedup->buckets[bucket]; entry; entry = entry->next) {
        if (entry->hash == hash && entry->length == len &&
            memcmp(entry->data, str, len) == 0) {
            // Found duplicate
            entry->ref_count++;
            dedup->bytes_saved += len + 1;
            return entry->data;
        }
    }
    
    // Create new entry
    VjDedupEntry* entry = static_cast<VjDedupEntry*>(vj_heap_alloc(sizeof(VjDedupEntry)));
    if (!entry) return str;
    
    entry->data = static_cast<decltype(entry->data)>(vj_heap_alloc(len + 1));
    if (!entry->data) {
        vj_heap_free(entry);
        return str;
    }
    
    memcpy(entry->data, str, len);
    entry->data[len] = '\0';
    entry->length = len;
    entry->hash = hash;
    entry->ref_count = 1;
    entry->next = dedup->buckets[bucket];
    dedup->buckets[bucket] = entry;
    dedup->entry_count++;
    
    return entry->data;
}

bool dedup_contains_state(const StringDedupState* dedup, const char* str, size_t len) {
    if (!dedup || !str) return false;

    uint32_t const hash = dedup_hash(str, len);
    size_t const bucket = hash % dedup->bucket_count;

    for (VjDedupEntry const* entry = dedup->buckets[bucket]; entry; entry = entry->next) {
        if (entry->hash == hash && entry->length == len &&
            memcmp(entry->data, str, len) == 0) {
            return true;
        }
    }

    return false;
}

void dedup_stats_state(const StringDedupState* dedup,
                    size_t* total_strings,
                    size_t* unique_strings,
                    size_t* bytes_saved) {
    if (!dedup) {
        if (total_strings) *total_strings = 0;
        if (unique_strings) *unique_strings = 0;
        if (bytes_saved) *bytes_saved = 0;
        return;
    }
    
    if (total_strings) *total_strings = dedup->total_adds;
    if (unique_strings) *unique_strings = dedup->entry_count;
    if (bytes_saved) *bytes_saved = dedup->bytes_saved;
}

void dedup_destroy_state(StringDedupState* dedup) {
    if (!dedup) return;
    
    for (size_t i = 0; i < dedup->bucket_count; i++) {
        VjDedupEntry* entry = dedup->buckets[i];
        while (entry) {
            VjDedupEntry* next = entry->next;
            vj_heap_free(entry->data);
            vj_heap_free(entry);
            entry = next;
        }
    }
    
    vj_heap_free(dedup->buckets);
    vj_heap_free(dedup);
}

// ============================================================================
// Compressed String
// ============================================================================

static bool should_compress_rle(const char* str, size_t len) {
    if (len < VJ_STR_COMPRESS_MIN_LEN) return false;
    
    // Check if string has repeated characters
    size_t runs = 0;
    size_t run_len = 1;
    
    for (size_t i = 1; i < len; i++) {
        if (str[i] == str[i-1]) {
            run_len++;
        } else {
            if (run_len >= 3) runs++;
            run_len = 1;
        }
    }
    if (run_len >= 3) runs++;
    
    // Worth compressing if we have several runs
    return runs >= 2;
}

VjCompressedString* cstr_create_state(const char* str, size_t len) {
    if (should_compress_rle(str, len)) {
        return cstr_create_with_method_state(str, len, VJ_STR_COMPRESS_RLE);
    }
    return cstr_create_with_method_state(str, len, VJ_STR_COMPRESS_NONE);
}

VjCompressedString* cstr_create_with_method_state(const char* str, size_t len,
                                                VjStrCompressMethod method) {
    VjCompressedString* cstr = static_cast<VjCompressedString*>(vj_heap_calloc(1, sizeof(VjCompressedString)));
    if (!cstr) return nullptr;
    
    cstr->method = method;
    cstr->hash = dedup_hash(str, len);
    
    switch (method) {
        case VJ_STR_COMPRESS_RLE:
            cstr->storage.rle = rle_encode_state(str, len);
            if (!cstr->storage.rle) {
                // Fall back to uncompressed
                cstr->method = VJ_STR_COMPRESS_NONE;
                goto store_raw;
            }
            break;
            
        case VJ_STR_COMPRESS_ROPE:
            cstr->storage.rope = rope_create_state(str, len);
            if (!cstr->storage.rope) {
                cstr->method = VJ_STR_COMPRESS_NONE;
                goto store_raw;
            }
            break;
            
        case VJ_STR_COMPRESS_NONE:
        case VJ_STR_COMPRESS_DICT:
        default:
        store_raw:
            cstr->method = VJ_STR_COMPRESS_NONE;
            cstr->storage.raw.data = static_cast<char*>(vj_heap_alloc(len + 1));
            if (!cstr->storage.raw.data) {
                vj_heap_free(cstr);
                return nullptr;
            }
            memcpy(cstr->storage.raw.data, str, len);
            cstr->storage.raw.data[len] = '\0';
            cstr->storage.raw.length = len;
            break;
    }
    
    return cstr;
}

size_t cstr_length_state(const VjCompressedString* cstr) {
    if (!cstr) return 0;
    
    switch (cstr->method) {
        case VJ_STR_COMPRESS_RLE:
            return cstr->storage.rle ? cstr->storage.rle->decoded_len : 0;
        case VJ_STR_COMPRESS_ROPE:
            return vj_rope_length(cstr->storage.rope);
        case VJ_STR_COMPRESS_NONE:
        case VJ_STR_COMPRESS_DICT:
        default:
            return cstr->storage.raw.length;
    }
}

int cstr_char_at_state(const VjCompressedString* cstr, size_t pos) {
    if (!cstr) return -1;
    
    switch (cstr->method) {
        case VJ_STR_COMPRESS_RLE:
            return rle_char_at_state(cstr->storage.rle, pos);
        case VJ_STR_COMPRESS_ROPE:
            return rope_char_at_state(cstr->storage.rope, pos);
        case VJ_STR_COMPRESS_NONE:
        case VJ_STR_COMPRESS_DICT:
        default:
            if (pos >= cstr->storage.raw.length) return -1;
            return (unsigned char)cstr->storage.raw.data[pos];
    }
}

const char* cstr_data_state(const VjCompressedString* cstr, size_t* out_len) {
    if (!cstr) {
        if (out_len) *out_len = 0;
        return nullptr;
    }
    
    switch (cstr->method) {
        case VJ_STR_COMPRESS_RLE:
            return rle_decode_state(cstr->storage.rle, out_len);
        case VJ_STR_COMPRESS_ROPE:
            return rope_to_string_state(cstr->storage.rope, out_len);
        case VJ_STR_COMPRESS_NONE:
        case VJ_STR_COMPRESS_DICT:
        default:
            if (out_len) *out_len = cstr->storage.raw.length;
            return cstr->storage.raw.data;
    }
}

VjCompressedString* cstr_concat_state(const VjCompressedString* a,
                                    const VjCompressedString* b) {
    if (!a && !b) return nullptr;
    
    size_t len_a = 0;
    size_t len_b = 0;
    const char* data_a = a ? cstr_data_state(a, &len_a) : nullptr;
    const char* data_b = b ? cstr_data_state(b, &len_b) : nullptr;
    
    if (!data_a) {
        return cstr_create_state(data_b, len_b);
    }
    if (!data_b) {
        return cstr_create_state(data_a, len_a);
    }
    
    // Create with rope for efficient concatenation
    VjRope* rope = rope_create_state(data_a, len_a);
    if (!rope) {
        if (a && a->method != VJ_STR_COMPRESS_NONE) vj_heap_free((void*)data_a);
        if (b && b->method != VJ_STR_COMPRESS_NONE) vj_heap_free((void*)data_b);
        return nullptr;
    }
    rope = rope_append_state(rope, data_b, len_b);
    if (!rope) {
        if (a && a->method != VJ_STR_COMPRESS_NONE) vj_heap_free((void*)data_a);
        if (b && b->method != VJ_STR_COMPRESS_NONE) vj_heap_free((void*)data_b);
        return nullptr;
    }
    
    VjCompressedString* cstr = static_cast<VjCompressedString*>(vj_heap_calloc(1, sizeof(VjCompressedString)));
    if (!cstr) {
        rope_destroy_state(rope);
        return nullptr;
    }
    
    cstr->method = VJ_STR_COMPRESS_ROPE;
    cstr->storage.rope = rope;
    
    // Need to free if we decoded
    if (a && a->method != VJ_STR_COMPRESS_NONE) {
        vj_heap_free((void*)data_a);
    }
    if (b && b->method != VJ_STR_COMPRESS_NONE) {
        vj_heap_free((void*)data_b);
    }
    
    return cstr;
}

int cstr_compare_state(const VjCompressedString* a, const VjCompressedString* b) {
    if (!a && !b) return 0;
    if (!a) return -1;
    if (!b) return 1;
    
    size_t len_a = 0;
    size_t len_b = 0;
    const char* data_a = cstr_data_state(a, &len_a);
    const char* data_b = cstr_data_state(b, &len_b);

    size_t const min_len = len_a < len_b ? len_a : len_b;
    int const cmp = memcmp(data_a, data_b, min_len);

    if (a->method != VJ_STR_COMPRESS_NONE) vj_heap_free((void*)data_a);
    if (b->method != VJ_STR_COMPRESS_NONE) vj_heap_free((void*)data_b);
    
    if (cmp != 0) return cmp;
    if (len_a < len_b) return -1;
    if (len_a > len_b) return 1;
    return 0;
}

uint32_t cstr_hash_state(const VjCompressedString* cstr) {
    return cstr ? cstr->hash : 0;
}

void cstr_destroy_state(VjCompressedString* cstr) {
    if (!cstr) return;
    
    switch (cstr->method) {
        case VJ_STR_COMPRESS_RLE:
            rle_destroy_state(cstr->storage.rle);
            break;
        case VJ_STR_COMPRESS_ROPE:
            rope_destroy_state(cstr->storage.rope);
            break;
        case VJ_STR_COMPRESS_NONE:
        case VJ_STR_COMPRESS_DICT:
        default:
            vj_heap_free(cstr->storage.raw.data);
            break;
    }
    
vj_heap_free(cstr);
}

// NOLINTEND(misc-use-anonymous-namespace)

}  // namespace vj::runtime::detail

namespace vj::runtime {
VjRLEString* rle_encode_impl(const char* src, size_t len) {
    return detail::rle_encode_state(src, len);
}

char* rle_decode_impl(const VjRLEString* rle, size_t* out_len) {
    return detail::rle_decode_state(rle, out_len);
}

int rle_char_at_impl(const VjRLEString* rle, size_t pos) {
    return detail::rle_char_at_state(rle, pos);
}

float rle_ratio_impl(const VjRLEString* rle) {
    return detail::rle_ratio_state(rle);
}

void rle_destroy_impl(VjRLEString* rle) {
    detail::rle_destroy_state(rle);
}

VjRope* rope_create_impl(const char* str, size_t len) {
    return detail::rope_create_state(str, len);
}

VjRope* rope_create_empty_impl(void) {
    return detail::rope_create_empty_state();
}

VjRope* rope_concat_impl(VjRope* left, VjRope* right) {
    return detail::rope_concat_state(left, right);
}

VjRope* rope_append_impl(VjRope* rope, const char* str, size_t len) {
    return detail::rope_append_state(rope, str, len);
}

VjRope* rope_substring_impl(const VjRope* rope, size_t start, size_t len) {
    return detail::rope_substring_state(rope, start, len);
}

int rope_char_at_impl(const VjRope* rope, size_t pos) {
    return detail::rope_char_at_state(rope, pos);
}

char* rope_to_string_impl(const VjRope* rope, size_t* out_len) {
    return detail::rope_to_string_state(rope, out_len);
}

void rope_rebalance_impl(VjRope* rope) {
    detail::rope_rebalance_state(rope);
}

void rope_destroy_impl(VjRope* rope) {
    detail::rope_destroy_state(rope);
}

VjStringDedup* dedup_create_impl(size_t initial_capacity) {
    return reinterpret_cast<VjStringDedup*>(detail::dedup_create_state(initial_capacity));
}

const char* dedup_string_impl(VjStringDedup* dedup, const char* str, size_t len) {
    return detail::dedup_string_state(reinterpret_cast<detail::StringDedupState*>(dedup), str, len);
}

bool dedup_contains_impl(const VjStringDedup* dedup, const char* str, size_t len) {
    return detail::dedup_contains_state(reinterpret_cast<const detail::StringDedupState*>(dedup), str, len);
}

void dedup_stats_impl(const VjStringDedup* dedup, size_t* total_strings, size_t* unique_strings, size_t* bytes_saved) {
    detail::dedup_stats_state(reinterpret_cast<const detail::StringDedupState*>(dedup), total_strings, unique_strings, bytes_saved);
}

void dedup_destroy_impl(VjStringDedup* dedup) {
    detail::dedup_destroy_state(reinterpret_cast<detail::StringDedupState*>(dedup));
}

VjCompressedString* cstr_create_impl(const char* str, size_t len) {
    return detail::cstr_create_state(str, len);
}

VjCompressedString* cstr_create_with_method_impl(const char* str, size_t len, VjStrCompressMethod method) {
    return detail::cstr_create_with_method_state(str, len, method);
}

size_t cstr_length_impl(const VjCompressedString* cstr) {
    return detail::cstr_length_state(cstr);
}

int cstr_char_at_impl(const VjCompressedString* cstr, size_t pos) {
    return detail::cstr_char_at_state(cstr, pos);
}

const char* cstr_data_impl(const VjCompressedString* cstr, size_t* out_len) {
    return detail::cstr_data_state(cstr, out_len);
}

VjCompressedString* cstr_concat_impl(const VjCompressedString* a, const VjCompressedString* b) {
    return detail::cstr_concat_state(a, b);
}

int cstr_compare_impl(const VjCompressedString* a, const VjCompressedString* b) {
    return detail::cstr_compare_state(a, b);
}

uint32_t cstr_hash_impl(const VjCompressedString* cstr) {
    return detail::cstr_hash_state(cstr);
}

void cstr_destroy_impl(VjCompressedString* cstr) {
    detail::cstr_destroy_state(cstr);
}

}  // namespace vj::runtime
