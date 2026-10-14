/**
 * VJ Language Secure Random Number Generator
 * 
 * Provides cryptographically secure random number generation
 * using OS-provided facilities (urandom, CryptGenRandom, etc.)
 */

#ifndef VJ_SECURE_RANDOM_HPP
#define VJ_SECURE_RANDOM_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Error Codes
// ============================================================================

enum VjRandomError : int {
    VJ_RANDOM_OK = 0,
    VJ_RANDOM_ERROR_INIT_FAILED,
    VJ_RANDOM_ERROR_ENTROPY_EXHAUSTED,
    VJ_RANDOM_ERROR_INVALID_RANGE,
    VJ_RANDOM_ERROR_BUFFER_TOO_SMALL,
    VJ_RANDOM_ERROR_NOT_AVAILABLE,
};

// ============================================================================
// Secure Random Context (Opaque)
// ============================================================================

struct VjSecureRandom;

// ============================================================================
// Initialization & Cleanup
// ============================================================================

/**
 * Initialize the global secure random generator.
 * Must be called before using any secure random functions.
 * Thread-safe.
 */
VjRandomError vj_secure_random_init(void);

/**
 * Shutdown the global secure random generator.
 */
void vj_secure_random_shutdown(void);

/**
 * Create a new secure random context.
 * Returns NULL on failure.
 */
VjSecureRandom* vj_secure_random_create(void);

/**
 * Destroy a secure random context.
 */
void vj_secure_random_destroy(VjSecureRandom* rng);

// ============================================================================
// Raw Bytes Generation
// ============================================================================

/**
 * Fill buffer with cryptographically secure random bytes.
 * Uses the global random generator.
 */
VjRandomError vj_secure_random_bytes(void* buffer, size_t size);

/**
 * Fill buffer with cryptographically secure random bytes.
 * Uses a specific random context.
 */
VjRandomError vj_secure_random_bytes_ctx(VjSecureRandom* rng, void* buffer, size_t size);

// ============================================================================
// Integer Generation
// ============================================================================

/**
 * Generate a random 32-bit unsigned integer.
 */
VjRandomError vj_secure_random_u32(uint32_t* result);

/**
 * Generate a random 64-bit unsigned integer.
 */
VjRandomError vj_secure_random_u64(uint64_t* result);

/**
 * Generate a random 32-bit unsigned integer in range [0, max).
 * Unbiased generation using rejection sampling.
 */
VjRandomError vj_secure_random_u32_range(uint32_t max, uint32_t* result);

/**
 * Generate a random 64-bit unsigned integer in range [0, max).
 * Unbiased generation using rejection sampling.
 */
VjRandomError vj_secure_random_u64_range(uint64_t max, uint64_t* result);

/**
 * Generate a random 32-bit unsigned integer in range [min, max].
 */
VjRandomError vj_secure_random_u32_between(uint32_t min, uint32_t max, uint32_t* result);

/**
 * Generate a random 64-bit unsigned integer in range [min, max].
 */
VjRandomError vj_secure_random_u64_between(uint64_t min, uint64_t max, uint64_t* result);

// ============================================================================
// Floating Point Generation
// ============================================================================

/**
 * Generate a random float in range [0.0, 1.0).
 */
VjRandomError vj_secure_random_float(float* result);

/**
 * Generate a random double in range [0.0, 1.0).
 */
VjRandomError vj_secure_random_double(double* result);

/**
 * Generate a random double in range [min, max).
 */
VjRandomError vj_secure_random_double_range(double min, double max, double* result);

// ============================================================================
// Boolean Generation
// ============================================================================

/**
 * Generate a random boolean.
 */
VjRandomError vj_secure_random_bool(bool* result);

/**
 * Generate a random boolean with given probability of true.
 * probability should be in range [0.0, 1.0].
 */
VjRandomError vj_secure_random_bool_probability(double probability, bool* result);

// ============================================================================
// Array/String Operations
// ============================================================================

/**
 * Shuffle an array in-place using Fisher-Yates algorithm.
 */
VjRandomError vj_secure_random_shuffle(void* array, size_t count, size_t elem_size);

/**
 * Select a random element from an array.
 */
VjRandomError vj_secure_random_choice(
    const void* array,
    size_t count,
    size_t elem_size,
    void* result
);

/**
 * Generate a random string of given length from the provided alphabet.
 * The result buffer must have space for length + 1 bytes (for null terminator).
 */
VjRandomError vj_secure_random_string(
    const char* alphabet,
    size_t length,
    char* result
);

/**
 * Generate a random alphanumeric string.
 */
VjRandomError vj_secure_random_alphanumeric(size_t length, char* result);

/**
 * Generate a random hex string (lowercase).
 */
VjRandomError vj_secure_random_hex(size_t length, char* result);

/**
 * Generate a random base64 string.
 */
VjRandomError vj_secure_random_base64(size_t byte_count, char* result, size_t result_size);

// ============================================================================
// UUID Generation
// ============================================================================

/**
 * Generate a random UUID v4.
 * Buffer must be at least 37 bytes (36 chars + null terminator).
 */
VjRandomError vj_secure_random_uuid4(char* result);

/**
 * Generate a random UUID v4 as raw bytes.
 * Buffer must be exactly 16 bytes.
 */
VjRandomError vj_secure_random_uuid4_bytes(uint8_t* result);

// ============================================================================
// Token/Key Generation
// ============================================================================

/**
 * Generate a cryptographically secure token suitable for API keys, session tokens, etc.
 * Default length is 32 bytes (256 bits), encoded as hex (64 chars + null).
 */
VjRandomError vj_secure_random_token(size_t byte_length, char* result, size_t result_size);

/**
 * Generate a URL-safe base64 token.
 */
VjRandomError vj_secure_random_token_urlsafe(size_t byte_length, char* result, size_t result_size);

// ============================================================================
// Entropy Information
// ============================================================================

/**
 * Get available entropy in bits (if supported by OS).
 * Returns 0 if not available.
 */
size_t vj_secure_random_entropy_available(void);

/**
 * Check if secure random is available on this system.
 */
bool vj_secure_random_is_available(void);

/**
 * Get the name of the underlying random source.
 */
const char* vj_secure_random_source_name(void);

// ============================================================================
// Error Handling
// ============================================================================

/**
 * Get error message for error code.
 */
const char* vj_secure_random_error_str(VjRandomError error);


#endif // VJ_SECURE_RANDOM_H
