/**
 * VJ Language Secure Random Implementation
 * 
 * Uses OS-provided cryptographic random sources:
 * - Linux/macOS: /dev/urandom, getrandom() when available
 * - Windows: CryptGenRandom / BCryptGenRandom
 */

#include "vj/runtime/secure_random_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/secure_random.hpp"
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <stdint.h>


#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#else
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <cerrno>
#ifdef __linux__
#include <sys/syscall.h>
#include <linux/random.h>
#endif
#ifdef __APPLE__
#include <Security/SecRandom.h>
#include <Security/SecBase.h>
#endif
#endif
namespace vj::runtime::detail {

// Public functions use the C ABI; retain explicit internal linkage for the
// platform state and byte-generation helper.
// NOLINTBEGIN(misc-use-anonymous-namespace)


// ============================================================================
// Platform-Specific Implementation
// ============================================================================

#ifdef _WIN32

static BCRYPT_ALG_HANDLE g_hAlgorithm = nullptr;
static CRITICAL_SECTION g_lock;
static bool g_initialized = false;

VjRandomError secure_random_init_state(void) {
    if (g_initialized) return VJ_RANDOM_OK;
    
    InitializeCriticalSection(&g_lock);
    
    NTSTATUS status = BCryptOpenAlgorithmProvider(
        &g_hAlgorithm,
        BCRYPT_RNG_ALGORITHM,
        nullptr,
        0
    );
    
    if (!BCRYPT_SUCCESS(status)) {
        DeleteCriticalSection(&g_lock);
        return VJ_RANDOM_ERROR_INIT_FAILED;
    }
    
    g_initialized = true;
    return VJ_RANDOM_OK;
}

void secure_random_shutdown_state(void) {
    if (!g_initialized) return;
    
    if (g_hAlgorithm) {
        BCryptCloseAlgorithmProvider(g_hAlgorithm, 0);
        g_hAlgorithm = nullptr;
    }
    
    DeleteCriticalSection(&g_lock);
    g_initialized = false;
}

static VjRandomError platform_random_bytes(void* buffer, size_t size) {
    if (!g_initialized) {
        VjRandomError err = secure_random_init_state();
        if (err != VJ_RANDOM_OK) return err;
    }
    
    EnterCriticalSection(&g_lock);
    
    NTSTATUS status = BCryptGenRandom(
        g_hAlgorithm,
        (PUCHAR)buffer,
        (ULONG)size,
        0
    );
    
    LeaveCriticalSection(&g_lock);
    
    return BCRYPT_SUCCESS(status) ? VJ_RANDOM_OK : VJ_RANDOM_ERROR_ENTROPY_EXHAUSTED;
}

bool secure_random_is_available_state(void) {
    return true;  // BCrypt always available on modern Windows
}

const char* secure_random_source_name_state(void) {
    return "BCryptGenRandom";
}

size_t secure_random_entropy_available_state(void) {
    return 256;  // Windows doesn't expose entropy pool size
}

#else  // Unix-like systems

static int g_urandom_fd = -1;
// pthread types are supplied by the platform SDK's public pthread API.
// NOLINTNEXTLINE(misc-include-cleaner)
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static bool g_initialized = false;

VjRandomError secure_random_init_state(void) {
    if (g_initialized) return VJ_RANDOM_OK;
    
    pthread_mutex_lock(&g_lock);
    
    if (g_initialized) {
        pthread_mutex_unlock(&g_lock);
        return VJ_RANDOM_OK;
    }

#ifndef __APPLE__
    // Open /dev/urandom for fallback
    g_urandom_fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (g_urandom_fd < 0) {
        pthread_mutex_unlock(&g_lock);
        return VJ_RANDOM_ERROR_INIT_FAILED;
    }
#endif
    
    g_initialized = true;
    pthread_mutex_unlock(&g_lock);
    
    return VJ_RANDOM_OK;
}

void secure_random_shutdown_state(void) {
    pthread_mutex_lock(&g_lock);
    
    if (g_urandom_fd >= 0) {
        close(g_urandom_fd);
        g_urandom_fd = -1;
    }
    
    g_initialized = false;
    pthread_mutex_unlock(&g_lock);
}

static VjRandomError platform_random_bytes(void* buffer, size_t size) {
    if (!g_initialized) {
        VjRandomError const err = secure_random_init_state();
        if (err != VJ_RANDOM_OK) return err;
    }

#ifdef __APPLE__
    // Use SecRandomCopyBytes on macOS/iOS
    if (SecRandomCopyBytes(kSecRandomDefault, size, buffer) == errSecSuccess) {
        return VJ_RANDOM_OK;
    }
    return VJ_RANDOM_ERROR_ENTROPY_EXHAUSTED;

#elif defined(__linux__) && defined(SYS_getrandom)
    // Try getrandom() syscall first (Linux 3.17+)
    ssize_t result = syscall(SYS_getrandom, buffer, size, 0);
    if (result == (ssize_t)size) {
        return VJ_RANDOM_OK;
    }
    // Fall through to /dev/urandom
#endif
    
    // Fallback to /dev/urandom
    if (g_urandom_fd < 0) {
        return VJ_RANDOM_ERROR_NOT_AVAILABLE;
    }

    uint8_t* ptr = (uint8_t*)buffer;
    size_t remaining = size;
    
    while (remaining > 0) {
        // POSIX read API is selected by the platform C library.
        // NOLINTNEXTLINE(misc-include-cleaner)
        ssize_t const result = read(g_urandom_fd, ptr, remaining);
        if (result < 0) {
            if (errno == EINTR) continue;
            return VJ_RANDOM_ERROR_ENTROPY_EXHAUSTED;
        }
        if (result == 0) {
            return VJ_RANDOM_ERROR_ENTROPY_EXHAUSTED;
        }
        ptr += result;
        remaining -= result;
    }
    
    return VJ_RANDOM_OK;
}

bool secure_random_is_available_state(void) {
#ifdef __APPLE__
    return true;
#elif defined(__linux__) && defined(SYS_getrandom)
    // Check if getrandom is available
    uint8_t test;
    if (syscall(SYS_getrandom, &test, 1, 0) == 1) {
        return true;
    }
#endif
    // Check /dev/urandom
    // POSIX file-open API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    int const fd = open("/dev/urandom", O_RDONLY);
    if (fd >= 0) {
        close(fd);
        return true;
    }
    return false;
}

const char* secure_random_source_name_state(void) {
#ifdef __APPLE__
    return "SecRandomCopyBytes";
#elif defined(__linux__) && defined(SYS_getrandom)
    return "getrandom";
#else
    return "/dev/urandom";
#endif
}

size_t secure_random_entropy_available_state(void) {
#ifdef __linux__
    int fd = open("/proc/sys/kernel/random/entropy_avail", O_RDONLY);
    if (fd >= 0) {
        char buf[32];
        ssize_t n = read(fd, buf, sizeof(buf) - 1);
        close(fd);
        if (n > 0) {
            buf[n] = '\0';
            return (size_t)atoi(buf);
        }
    }
#endif
    return 0;  // Unknown
}

#endif  // Platform selection

// ============================================================================
// Secure Random Context
// ============================================================================

struct SecureRandomState {
    // For now, just a wrapper around global functions
    // Could add per-context state if needed
    bool initialized;
};

SecureRandomState* secure_random_create_state(void) {
    if (secure_random_init_state() != VJ_RANDOM_OK) {
        return nullptr;
    }
    
    SecureRandomState* rng = static_cast<SecureRandomState*>(vj_heap_calloc(1, sizeof(SecureRandomState)));
    if (rng) {
        rng->initialized = true;
    }
    return rng;
}

void secure_random_destroy_state(SecureRandomState* rng) {
    vj_heap_free(rng);
}

// ============================================================================
// Raw Bytes Generation
// ============================================================================

VjRandomError secure_random_bytes_state(void* buffer, size_t size) {
    if (!buffer || size == 0) return VJ_RANDOM_OK;
    return platform_random_bytes(buffer, size);
}

VjRandomError secure_random_bytes_ctx_state(SecureRandomState* rng, void* buffer, size_t size) {
    (void)rng;  // Currently just uses global
    return secure_random_bytes_state(buffer, size);
}

// ============================================================================
// Integer Generation
// ============================================================================

VjRandomError secure_random_u32_state(uint32_t* result) {
    if (!result) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    return secure_random_bytes_state(result, sizeof(*result));
}

VjRandomError secure_random_u64_state(uint64_t* result) {
    if (!result) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    return secure_random_bytes_state(result, sizeof(*result));
}

VjRandomError secure_random_u32_range_state(uint32_t max, uint32_t* result) {
    if (!result) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    if (max == 0) return VJ_RANDOM_ERROR_INVALID_RANGE;
    
    // Unbiased modulo using rejection sampling
    uint32_t const threshold = (UINT32_MAX - max + 1) % max;
    uint32_t r;
    
    do {
        VjRandomError const err = secure_random_u32_state(&r);
        if (err != VJ_RANDOM_OK) return err;
    } while (r < threshold);
    
    *result = r % max;
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_u64_range_state(uint64_t max, uint64_t* result) {
    if (!result) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    if (max == 0) return VJ_RANDOM_ERROR_INVALID_RANGE;

    uint64_t const threshold = (UINT64_MAX - max + 1) % max;
    uint64_t r;
    
    do {
        VjRandomError const err = secure_random_u64_state(&r);
        if (err != VJ_RANDOM_OK) return err;
    } while (r < threshold);
    
    *result = r % max;
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_u32_between_state(uint32_t min, uint32_t max, uint32_t* result) {
    if (min > max) return VJ_RANDOM_ERROR_INVALID_RANGE;
    if (min == max) {
        *result = min;
        return VJ_RANDOM_OK;
    }

    uint32_t const range = max - min + 1;
    uint32_t r;
    VjRandomError const err = secure_random_u32_range_state(range, &r);
    if (err != VJ_RANDOM_OK) return err;
    
    *result = min + r;
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_u64_between_state(uint64_t min, uint64_t max, uint64_t* result) {
    if (min > max) return VJ_RANDOM_ERROR_INVALID_RANGE;
    if (min == max) {
        *result = min;
        return VJ_RANDOM_OK;
    }

    uint64_t const range = max - min + 1;
    uint64_t r;
    VjRandomError const err = secure_random_u64_range_state(range, &r);
    if (err != VJ_RANDOM_OK) return err;
    
    *result = min + r;
    return VJ_RANDOM_OK;
}

// ============================================================================
// Floating Point Generation
// ============================================================================

VjRandomError secure_random_float_state(float* result) {
    if (!result) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    
    uint32_t r;
    VjRandomError const err = secure_random_u32_state(&r);
    if (err != VJ_RANDOM_OK) return err;
    
    // Use only 24 bits for float mantissa
    *result = (float)(r >> 8) / (float)(1 << 24);
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_double_state(double* result) {
    if (!result) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    
    uint64_t r;
    VjRandomError const err = secure_random_u64_state(&r);
    if (err != VJ_RANDOM_OK) return err;
    
    // Use 53 bits for double mantissa
    *result = (double)(r >> 11) / (double)((uint64_t)1 << 53);
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_double_range_state(double min, double max, double* result) {
    if (min > max) return VJ_RANDOM_ERROR_INVALID_RANGE;
    
    double r;
    VjRandomError const err = secure_random_double_state(&r);
    if (err != VJ_RANDOM_OK) return err;

    *result = min + (r * (max - min));
    return VJ_RANDOM_OK;
}

// ============================================================================
// Boolean Generation
// ============================================================================

VjRandomError secure_random_bool_state(bool* result) {
    if (!result) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    
    uint8_t r;
    VjRandomError const err = secure_random_bytes_state(&r, 1);
    if (err != VJ_RANDOM_OK) return err;
    
    *result = (r & 1) != 0;
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_bool_probability_state(double probability, bool* result) {
    if (!result) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    
    if (probability <= 0.0) {
        *result = false;
        return VJ_RANDOM_OK;
    }
    if (probability >= 1.0) {
        *result = true;
        return VJ_RANDOM_OK;
    }
    
    double r;
    VjRandomError const err = secure_random_double_state(&r);
    if (err != VJ_RANDOM_OK) return err;
    
    *result = r < probability;
    return VJ_RANDOM_OK;
}

// ============================================================================
// Array/String Operations
// ============================================================================

VjRandomError secure_random_shuffle_state(void* array, size_t count, size_t elem_size) {
    if (!array || count <= 1) return VJ_RANDOM_OK;

    uint8_t* arr = (uint8_t*)array;
    uint8_t* temp = static_cast<uint8_t*>(vj_heap_alloc(elem_size));
    if (!temp) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    
    // Fisher-Yates shuffle
    for (size_t i = count - 1; i > 0; i--) {
        uint64_t j;
        VjRandomError const err = secure_random_u64_range_state(i + 1, &j);
        if (err != VJ_RANDOM_OK) {
            vj_heap_free(temp);
            return err;
        }
        
        if (i != j) {
            memcpy(temp, arr + (i * elem_size), elem_size);
            memcpy(arr + (i * elem_size), arr + (j * elem_size), elem_size);
            memcpy(arr + (j * elem_size), temp, elem_size);
        }
    }
    
    vj_heap_free(temp);
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_choice_state(
    const void* array,
    size_t count,
    size_t elem_size,
    void* result
) {
    if (!array || !result || count == 0) return VJ_RANDOM_ERROR_INVALID_RANGE;
    
    uint64_t index;
    VjRandomError const err = secure_random_u64_range_state(count, &index);
    if (err != VJ_RANDOM_OK) return err;

    memcpy(result, (const uint8_t*)array + (index * elem_size), elem_size);
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_string_state(
    const char* alphabet,
    size_t length,
    char* result
) {
    if (!alphabet || !result) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;

    size_t const alphabet_len = strlen(alphabet);
    if (alphabet_len == 0) return VJ_RANDOM_ERROR_INVALID_RANGE;
    
    for (size_t i = 0; i < length; i++) {
        uint64_t index;
        VjRandomError const err = secure_random_u64_range_state(alphabet_len, &index);
        if (err != VJ_RANDOM_OK) return err;
        result[i] = alphabet[index];
    }
    
    result[length] = '\0';
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_alphanumeric_state(size_t length, char* result) {
    static const char alphabet[] = 
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    return secure_random_string_state(alphabet, length, result);
}

VjRandomError secure_random_hex_state(size_t length, char* result) {
    static const char alphabet[] = "0123456789abcdef";
    return secure_random_string_state(alphabet, length, result);
}

static const char BASE64_CHARS[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

VjRandomError secure_random_base64_state(size_t byte_count, char* result, size_t result_size) {
    size_t const needed = (((byte_count + 2) / 3) * 4) + 1;
    if (result_size < needed) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    
    uint8_t* bytes = static_cast<uint8_t*>(vj_heap_alloc(byte_count));
    if (!bytes) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;

    VjRandomError const err = secure_random_bytes_state(bytes, byte_count);
    if (err != VJ_RANDOM_OK) {
        vj_heap_free(bytes);
        return err;
    }

    size_t i;
    size_t j;
    for (i = 0, j = 0; i < byte_count; ) {
        uint32_t const octet_a = i < byte_count ? bytes[i++] : 0;
        uint32_t const octet_b = i < byte_count ? bytes[i++] : 0;
        uint32_t const octet_c = i < byte_count ? bytes[i++] : 0;

        uint32_t const triple = (octet_a << 16) | (octet_b << 8) | octet_c;

        result[j++] = BASE64_CHARS[(triple >> 18) & 0x3F];
        result[j++] = BASE64_CHARS[(triple >> 12) & 0x3F];
        result[j++] = BASE64_CHARS[(triple >> 6) & 0x3F];
        result[j++] = BASE64_CHARS[triple & 0x3F];
    }
    
    // Add padding
    size_t const mod = byte_count % 3;
    if (mod == 1) {
        result[j - 1] = '=';
        result[j - 2] = '=';
    } else if (mod == 2) {
        result[j - 1] = '=';
    }
    
    result[j] = '\0';
    vj_heap_free(bytes);
    return VJ_RANDOM_OK;
}

// ============================================================================
// UUID Generation
// ============================================================================

VjRandomError secure_random_uuid4_bytes_state(uint8_t* result) {
    VjRandomError const err = secure_random_bytes_state(result, 16);
    if (err != VJ_RANDOM_OK) return err;
    
    // Set version to 4 (random)
    result[6] = (result[6] & 0x0F) | 0x40;
    // Set variant to RFC 4122
    result[8] = (result[8] & 0x3F) | 0x80;
    
    return VJ_RANDOM_OK;
}

VjRandomError secure_random_uuid4_state(char* result) {
    uint8_t bytes[16];
    VjRandomError const err = secure_random_uuid4_bytes_state(bytes);
    if (err != VJ_RANDOM_OK) return err;
    
    snprintf(result, 37,
        "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        bytes[0], bytes[1], bytes[2], bytes[3],
        bytes[4], bytes[5],
        bytes[6], bytes[7],
        bytes[8], bytes[9],
        bytes[10], bytes[11], bytes[12], bytes[13], bytes[14], bytes[15]
    );
    
    return VJ_RANDOM_OK;
}

// ============================================================================
// Token Generation
// ============================================================================

VjRandomError secure_random_token_state(size_t byte_length, char* result, size_t result_size) {
    if (result_size < (byte_length * 2) + 1) {
        return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    }

    uint8_t* bytes = static_cast<uint8_t*>(vj_heap_alloc(byte_length));
    if (!bytes) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;

    VjRandomError const err = secure_random_bytes_state(bytes, byte_length);
    if (err != VJ_RANDOM_OK) {
        vj_heap_free(bytes);
        return err;
    }
    
    for (size_t i = 0; i < byte_length; i++) {
        snprintf(result + (i * 2), 3, "%02x", bytes[i]);
    }
    
    vj_heap_free(bytes);
    return VJ_RANDOM_OK;
}

static const char BASE64URL_CHARS[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

VjRandomError secure_random_token_urlsafe_state(size_t byte_length, char* result, size_t result_size) {
    size_t const needed = (((byte_length + 2) / 3) * 4) + 1;
    if (result_size < needed) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;
    
    uint8_t* bytes = static_cast<uint8_t*>(vj_heap_alloc(byte_length));
    if (!bytes) return VJ_RANDOM_ERROR_BUFFER_TOO_SMALL;

    VjRandomError const err = secure_random_bytes_state(bytes, byte_length);
    if (err != VJ_RANDOM_OK) {
        vj_heap_free(bytes);
        return err;
    }

    size_t i;
    size_t j;
    for (i = 0, j = 0; i < byte_length; ) {
        uint32_t const octet_a = i < byte_length ? bytes[i++] : 0;
        uint32_t const octet_b = i < byte_length ? bytes[i++] : 0;
        uint32_t const octet_c = i < byte_length ? bytes[i++] : 0;

        uint32_t const triple = (octet_a << 16) | (octet_b << 8) | octet_c;

        result[j++] = BASE64URL_CHARS[(triple >> 18) & 0x3F];
        result[j++] = BASE64URL_CHARS[(triple >> 12) & 0x3F];
        result[j++] = BASE64URL_CHARS[(triple >> 6) & 0x3F];
        result[j++] = BASE64URL_CHARS[triple & 0x3F];
    }
    
    // No padding for URL-safe base64
    result[j] = '\0';
    vj_heap_free(bytes);
    return VJ_RANDOM_OK;
}

// ============================================================================
// Error Handling
// ============================================================================

const char* secure_random_error_str_state(VjRandomError error) {
    switch (error) {
        case VJ_RANDOM_OK:
            return "success";
        case VJ_RANDOM_ERROR_INIT_FAILED:
            return "failed to initialize random generator";
        case VJ_RANDOM_ERROR_ENTROPY_EXHAUSTED:
            return "entropy pool exhausted";
        case VJ_RANDOM_ERROR_INVALID_RANGE:
            return "invalid range";
        case VJ_RANDOM_ERROR_BUFFER_TOO_SMALL:
            return "buffer too small";
        case VJ_RANDOM_ERROR_NOT_AVAILABLE:
            return "secure random not available";
        default:
            return "unknown error";
    }
}

// NOLINTEND(misc-use-anonymous-namespace)

}  // namespace vj::runtime::detail

namespace vj::runtime {
VjRandomError secure_random_init_impl(void) {
    return detail::secure_random_init_state();
}

void secure_random_shutdown_impl(void) {
    detail::secure_random_shutdown_state();
}

bool secure_random_is_available_impl(void) {
    return detail::secure_random_is_available_state();
}

const char* secure_random_source_name_impl(void) {
    return detail::secure_random_source_name_state();
}

size_t secure_random_entropy_available_impl(void) {
    return detail::secure_random_entropy_available_state();
}

VjSecureRandom* secure_random_create_impl(void) {
    return reinterpret_cast<VjSecureRandom*>(detail::secure_random_create_state());
}

void secure_random_destroy_impl(VjSecureRandom* rng) {
    detail::secure_random_destroy_state(reinterpret_cast<detail::SecureRandomState*>(rng));
}

VjRandomError secure_random_bytes_impl(void* buffer, size_t size) {
    return detail::secure_random_bytes_state(buffer, size);
}

VjRandomError secure_random_bytes_ctx_impl(VjSecureRandom* rng, void* buffer, size_t size) {
    return detail::secure_random_bytes_ctx_state(reinterpret_cast<detail::SecureRandomState*>(rng), buffer, size);
}

VjRandomError secure_random_u32_impl(uint32_t* result) {
    return detail::secure_random_u32_state(result);
}

VjRandomError secure_random_u64_impl(uint64_t* result) {
    return detail::secure_random_u64_state(result);
}

VjRandomError secure_random_u32_range_impl(uint32_t max, uint32_t* result) {
    return detail::secure_random_u32_range_state(max, result);
}

VjRandomError secure_random_u64_range_impl(uint64_t max, uint64_t* result) {
    return detail::secure_random_u64_range_state(max, result);
}

VjRandomError secure_random_u32_between_impl(uint32_t min, uint32_t max, uint32_t* result) {
    return detail::secure_random_u32_between_state(min, max, result);
}

VjRandomError secure_random_u64_between_impl(uint64_t min, uint64_t max, uint64_t* result) {
    return detail::secure_random_u64_between_state(min, max, result);
}

VjRandomError secure_random_float_impl(float* result) {
    return detail::secure_random_float_state(result);
}

VjRandomError secure_random_double_impl(double* result) {
    return detail::secure_random_double_state(result);
}

VjRandomError secure_random_double_range_impl(double min, double max, double* result) {
    return detail::secure_random_double_range_state(min, max, result);
}

VjRandomError secure_random_bool_impl(bool* result) {
    return detail::secure_random_bool_state(result);
}

VjRandomError secure_random_bool_probability_impl(double probability, bool* result) {
    return detail::secure_random_bool_probability_state(probability, result);
}

VjRandomError secure_random_shuffle_impl(void* array, size_t count, size_t elem_size) {
    return detail::secure_random_shuffle_state(array, count, elem_size);
}

VjRandomError secure_random_choice_impl(const void* array, size_t count, size_t elem_size, void* result) {
    return detail::secure_random_choice_state(array, count, elem_size, result);
}

VjRandomError secure_random_string_impl(const char* alphabet, size_t length, char* result) {
    return detail::secure_random_string_state(alphabet, length, result);
}

VjRandomError secure_random_alphanumeric_impl(size_t length, char* result) {
    return detail::secure_random_alphanumeric_state(length, result);
}

VjRandomError secure_random_hex_impl(size_t length, char* result) {
    return detail::secure_random_hex_state(length, result);
}

VjRandomError secure_random_base64_impl(size_t byte_count, char* result, size_t result_size) {
    return detail::secure_random_base64_state(byte_count, result, result_size);
}

VjRandomError secure_random_uuid4_impl(char* result) {
    return detail::secure_random_uuid4_state(result);
}

VjRandomError secure_random_uuid4_bytes_impl(uint8_t* result) {
    return detail::secure_random_uuid4_bytes_state(result);
}

VjRandomError secure_random_token_impl(size_t byte_length, char* result, size_t result_size) {
    return detail::secure_random_token_state(byte_length, result, result_size);
}

VjRandomError secure_random_token_urlsafe_impl(size_t byte_length, char* result, size_t result_size) {
    return detail::secure_random_token_urlsafe_state(byte_length, result, result_size);
}

const char* secure_random_error_str_impl(VjRandomError error) {
    return detail::secure_random_error_str_state(error);
}

}  // namespace vj::runtime
