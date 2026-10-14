/**
 * @file str_compress.h
 * @brief String Compression and Optimization
 * 
 * This module provides string compression and optimization techniques:
 * - Run-length encoding (RLE) for repetitive strings
 * - Rope data structure for efficient concatenation
 * - String deduplication
 * - Compressed string storage
 */

#ifndef VJ_STR_COMPRESS_HPP
#define VJ_STR_COMPRESS_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// ============================================================================
// Constants
// ============================================================================

/** Minimum string length for compression to be worthwhile */
#ifdef __cplusplus
inline constexpr size_t VJ_STR_COMPRESS_MIN_LEN = 16;

/** Maximum RLE run length */
inline constexpr size_t VJ_RLE_MAX_RUN = 255;

/** Rope node branching factor */
inline constexpr size_t VJ_ROPE_BRANCH_FACTOR = 4;

/** Maximum leaf size in rope */
inline constexpr size_t VJ_ROPE_MAX_LEAF_SIZE = 256;
#else
#define VJ_STR_COMPRESS_MIN_LEN    16

/** Maximum RLE run length */
#define VJ_RLE_MAX_RUN             255

/** Rope node branching factor */
#define VJ_ROPE_BRANCH_FACTOR      4

/** Maximum leaf size in rope */
#define VJ_ROPE_MAX_LEAF_SIZE      256
#endif

// ============================================================================
// Compression Types
// ============================================================================

/**
 * String compression method.
 */
enum VjStrCompressMethod {
    VJ_STR_COMPRESS_NONE,      // Uncompressed
    VJ_STR_COMPRESS_RLE,       // Run-length encoding
    VJ_STR_COMPRESS_DICT,      // Dictionary-based (short codes)
    VJ_STR_COMPRESS_ROPE,      // Rope structure (for concat)
};

// ============================================================================
// Run-Length Encoding
// ============================================================================

/**
 * RLE-encoded string.
 * Format: [char, count] pairs where count > 1, or [char, 0] for single chars.
 */
struct VjRLEString {
    uint8_t* data;           // Encoded data
    size_t size;             // Size of encoded data
    size_t decoded_len;      // Length when decoded
    size_t capacity;         // Allocated capacity
};

/**
 * Create an RLE-encoded string.
 * @param src Source string
 * @param len Length of source string
 * @return RLE-encoded string, or NULL on failure
 */
VjRLEString* vj_rle_encode(const char* src, size_t len);

/**
 * Decode an RLE-encoded string.
 * @param rle RLE-encoded string
 * @param out_len Output parameter for decoded length
 * @return Decoded string (caller must free)
 */
char* vj_rle_decode(const VjRLEString* rle, size_t* out_len);

/**
 * Get a character from RLE string at position.
 * @param rle RLE-encoded string
 * @param pos Position
 * @return Character at position, or -1 if out of bounds
 */
int vj_rle_char_at(const VjRLEString* rle, size_t pos);

/**
 * Get compression ratio.
 * @return Ratio of compressed/original (< 1.0 means compressed)
 */
float vj_rle_ratio(const VjRLEString* rle);

/**
 * Destroy RLE string.
 */
void vj_rle_destroy(VjRLEString* rle);

// ============================================================================
// Rope Data Structure
// ============================================================================

/**
 * Rope node type.
 */
enum VjRopeNodeType {
    VJ_ROPE_LEAF,     // Leaf node with string data
    VJ_ROPE_CONCAT,   // Concatenation node
};

struct VjRopeLeafData {
    char* data;
    size_t capacity;
};

struct VjRopeConcatData {
    struct VjRopeNode* left;
    struct VjRopeNode* right;
};

/**
 * Rope node.
 */
struct VjRopeNode {
    VjRopeNodeType type;
    size_t length;           // Total length of this subtree
    size_t weight;           // Weight for balancing
    
    union {
        VjRopeLeafData leaf;
        VjRopeConcatData concat;
    } data;
};

/**
 * Rope string - efficient for concatenation and substring operations.
 */
struct VjRope {
    VjRopeNode* root;    // Root node
    size_t length;       // Total length
    size_t node_count;   // Number of nodes
    size_t depth;        // Tree depth
};

/**
 * Create a new rope from a string.
 * @param str Source string
 * @param len Length of source string
 * @return New rope, or NULL on failure
 */
VjRope* vj_rope_create(const char* str, size_t len);

/**
 * Create an empty rope.
 * @return New empty rope
 */
VjRope* vj_rope_create_empty(void);

/**
 * Concatenate two ropes.
 * @param left Left rope (consumed)
 * @param right Right rope (consumed)
 * @return New rope with concatenated content
 */
VjRope* vj_rope_concat(VjRope* left, VjRope* right);

/**
 * Append a string to rope.
 * @param rope Target rope
 * @param str String to append
 * @param len Length of string
 * @return Updated rope
 */
VjRope* vj_rope_append(VjRope* rope, const char* str, size_t len);

/**
 * Get substring from rope.
 * @param rope Source rope
 * @param start Start position
 * @param len Length of substring
 * @return New rope with substring
 */
VjRope* vj_rope_substring(const VjRope* rope, size_t start, size_t len);

/**
 * Get character at position.
 * @param rope Source rope
 * @param pos Position
 * @return Character at position, or -1 if out of bounds
 */
int vj_rope_char_at(const VjRope* rope, size_t pos);

/**
 * Flatten rope to contiguous string.
 * @param rope Source rope
 * @param out_len Output parameter for length
 * @return Flattened string (caller must free)
 */
char* vj_rope_to_string(const VjRope* rope, size_t* out_len);

/**
 * Get rope length.
 */
static inline size_t vj_rope_length(const VjRope* rope) {
    return rope ? rope->length : 0;
}

/**
 * Rebalance rope for optimal performance.
 */
void vj_rope_rebalance(VjRope* rope);

/**
 * Destroy rope.
 */
void vj_rope_destroy(VjRope* rope);

// ============================================================================
// String Deduplication
// ============================================================================

/**
 * String deduplication table.
 */
struct VjStringDedup;

/**
 * Create a string deduplication table.
 * @param initial_capacity Initial capacity
 * @return New dedup table
 */
VjStringDedup* vj_dedup_create(size_t initial_capacity);

/**
 * Deduplicate a string.
 * Returns a pointer to an existing identical string if found,
 * otherwise adds this string and returns a pointer to it.
 * 
 * @param dedup Deduplication table
 * @param str String to deduplicate
 * @param len Length of string
 * @return Pointer to deduplicated string
 */
const char* vj_dedup_string(VjStringDedup* dedup, const char* str, size_t len);

/**
 * Check if string is deduplicated.
 * @param dedup Deduplication table
 * @param str String to check
 * @return true if string is in table
 */
bool vj_dedup_contains(const VjStringDedup* dedup, const char* str, size_t len);

/**
 * Get deduplication statistics.
 * @param dedup Deduplication table
 * @param total_strings Output: total strings added
 * @param unique_strings Output: unique strings stored
 * @param bytes_saved Output: bytes saved by deduplication
 */
void vj_dedup_stats(const VjStringDedup* dedup, 
                    size_t* total_strings,
                    size_t* unique_strings,
                    size_t* bytes_saved);

/**
 * Destroy deduplication table.
 */
void vj_dedup_destroy(VjStringDedup* dedup);

// ============================================================================
// Compressed String
// ============================================================================

/**
 * A string that may be compressed.
 */
struct VjCompressedStringRaw {
    char* data;
    size_t length;
};

struct VjCompressedString {
    VjStrCompressMethod method;  // Compression method used
    union {
        VjCompressedStringRaw raw;
        VjRLEString* rle;        // RLE-compressed
        VjRope* rope;            // Rope structure
    } storage;
    uint32_t hash;               // Cached hash value
    uint16_t flags;              // Flags
    uint16_t _pad;               // Padding
};

/**
 * Create a compressed string.
 * Automatically chooses the best compression method.
 * @param str Source string
 * @param len Length
 * @return Compressed string
 */
VjCompressedString* vj_cstr_create(const char* str, size_t len);

/**
 * Create compressed string with specific method.
 */
VjCompressedString* vj_cstr_create_with_method(const char* str, size_t len,
                                                VjStrCompressMethod method);

/**
 * Get string length.
 */
size_t vj_cstr_length(const VjCompressedString* cstr);

/**
 * Get character at position.
 */
int vj_cstr_char_at(const VjCompressedString* cstr, size_t pos);

/**
 * Get string data (may decompress).
 * @param cstr Compressed string
 * @param out_len Output length
 * @return String data (may need to be freed if was compressed)
 */
const char* vj_cstr_data(const VjCompressedString* cstr, size_t* out_len);

/**
 * Concatenate compressed strings.
 */
VjCompressedString* vj_cstr_concat(const VjCompressedString* a,
                                    const VjCompressedString* b);

/**
 * Compare compressed strings.
 */
int vj_cstr_compare(const VjCompressedString* a, const VjCompressedString* b);

/**
 * Get hash of compressed string.
 */
uint32_t vj_cstr_hash(const VjCompressedString* cstr);

/**
 * Destroy compressed string.
 */
void vj_cstr_destroy(VjCompressedString* cstr);

#endif // VJ_STR_COMPRESS_H
