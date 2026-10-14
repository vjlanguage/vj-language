/**
 * VJ Secure Random Tests
 */

#include <cstdio>
#include <cstdint>
#include "../test.h"
#include "vj/secure_random.hpp"
#include "vj/secure_random_view.hpp"

#include <cstring>

// ============================================================================
// Initialization Tests
// ============================================================================

TEST(test_secure_random_init) {
    VjRandomError err = vj_secure_random_init();
    ASSERT(err == VJ_RANDOM_OK, "Should initialize successfully");
    
    // Double init should be safe
    err = vj_secure_random_init();
    ASSERT(err == VJ_RANDOM_OK, "Double init should be safe");
}

TEST(test_secure_random_available) {
    bool const available = vj_secure_random_is_available();
    ASSERT(available == true, "Secure random should be available");
}

TEST(test_secure_random_source_name) {
    const char* name = vj_secure_random_source_name();
    ASSERT(name != nullptr, "Should return source name");
    ASSERT(strlen(name) > 0, "Source name should not be empty");
    printf("  Random source: %s\n", name);
}

TEST(test_secure_random_create_destroy) {
    vj::SecureRandomGuard rng;
    ASSERT(rng, "Should create random context");
    ASSERT(rng.view(), "Should expose a borrowed random context view");
}

// ============================================================================
// Bytes Generation Tests
// ============================================================================

TEST(test_secure_random_bytes) {
    uint8_t buffer[64] = {};

    VjRandomError const err = vj_secure_random_bytes(buffer, 64);
    ASSERT(err == VJ_RANDOM_OK, "Should generate bytes");
    
    // Check that buffer is not all zeros (statistically improbable)
    int nonzero = 0;
    for (int i = 0; i < 64; i++) {
        if (buffer[i] != 0) nonzero++;
    }
    ASSERT(nonzero > 0, "Buffer should have non-zero bytes");
}

TEST(test_secure_random_bytes_uniqueness) {
    uint8_t buffer1[32];
    uint8_t buffer2[32];

    vj_secure_random_bytes(buffer1, 32);
    vj_secure_random_bytes(buffer2, 32);
    
    // Two random 32-byte buffers should be different
    ASSERT(memcmp(buffer1, buffer2, 32) != 0, "Two random buffers should differ");
}

// ============================================================================
// Integer Generation Tests
// ============================================================================

TEST(test_secure_random_u32) {
    uint32_t values[100];
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_u32(&values[i]);
        ASSERT(err == VJ_RANDOM_OK, "Should generate u32");
    }
    
    // Check for some variety
    int unique = 1;
    for (int i = 1; i < 100; i++) {
        if (values[i] != values[0]) unique++;
    }
    ASSERT(unique > 10, "Should have variety in random u32s");
}

TEST(test_secure_random_u64) {
    uint64_t values[100];
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_u64(&values[i]);
        ASSERT(err == VJ_RANDOM_OK, "Should generate u64");
    }
    
    int unique = 1;
    for (int i = 1; i < 100; i++) {
        if (values[i] != values[0]) unique++;
    }
    ASSERT(unique > 10, "Should have variety in random u64s");
}

TEST(test_secure_random_u32_range) {
    uint32_t value;
    
    // Test with max = 10
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_u32_range(10, &value);
        ASSERT(err == VJ_RANDOM_OK, "Should generate");
        ASSERT(value < 10, "Value should be in range [0, 10)");
    }
    
    // Test with max = 1 (should always return 0)
    for (int i = 0; i < 10; i++) {
        VjRandomError const err = vj_secure_random_u32_range(1, &value);
        ASSERT(err == VJ_RANDOM_OK, "Should generate");
        ASSERT(value == 0, "Value should be 0 when max=1");
    }
    
    // Test with max = 0 (should error)
    VjRandomError const err = vj_secure_random_u32_range(0, &value);
    ASSERT(err == VJ_RANDOM_ERROR_INVALID_RANGE, "Should error on max=0");
}

TEST(test_secure_random_u32_between) {
    uint32_t value;
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_u32_between(10, 20, &value);
        ASSERT(err == VJ_RANDOM_OK, "Should generate");
        ASSERT(value >= 10 && value <= 20, "Value should be in range [10, 20]");
    }
    
    // Test same min and max
    VjRandomError const err = vj_secure_random_u32_between(42, 42, &value);
    ASSERT(err == VJ_RANDOM_OK, "Should handle same min/max");
    ASSERT(value == 42, "Should return the only value");
}

// ============================================================================
// Floating Point Generation Tests
// ============================================================================

TEST(test_secure_random_float) {
    float value;
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_float(&value);
        ASSERT(err == VJ_RANDOM_OK, "Should generate float");
        ASSERT(value >= 0.0F && value < 1.0F, "Float should be in [0, 1)");
    }
}

TEST(test_secure_random_double) {
    double value;
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_double(&value);
        ASSERT(err == VJ_RANDOM_OK, "Should generate double");
        ASSERT(value >= 0.0 && value < 1.0, "Double should be in [0, 1)");
    }
}

TEST(test_secure_random_double_range) {
    double value;
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_double_range(-10.0, 10.0, &value);
        ASSERT(err == VJ_RANDOM_OK, "Should generate");
        ASSERT(value >= -10.0 && value < 10.0, "Value should be in range");
    }
}

// ============================================================================
// Boolean Generation Tests
// ============================================================================

TEST(test_secure_random_bool) {
    int true_count = 0;
    int false_count = 0;
    
    for (int i = 0; i < 1000; i++) {
        bool value;
        VjRandomError const err = vj_secure_random_bool(&value);
        ASSERT(err == VJ_RANDOM_OK, "Should generate bool");
        if (value) {
            true_count++;
        } else {
            false_count++;
        }
    }
    
    // Should have rough 50/50 distribution
    ASSERT(true_count > 300, "Should have reasonable true count");
    ASSERT(false_count > 300, "Should have reasonable false count");
}

TEST(test_secure_random_bool_probability) {
    bool value;
    
    // Probability 0 should always return false
    for (int i = 0; i < 10; i++) {
        vj_secure_random_bool_probability(0.0, &value);
        ASSERT(value == false, "P=0 should always be false");
    }
    
    // Probability 1 should always return true
    for (int i = 0; i < 10; i++) {
        vj_secure_random_bool_probability(1.0, &value);
        ASSERT(value == true, "P=1 should always be true");
    }
}

// ============================================================================
// String Generation Tests
// ============================================================================

TEST(test_secure_random_string) {
    char result[33];

    VjRandomError const err = vj_secure_random_string("abc", 32, result);
    ASSERT(err == VJ_RANDOM_OK, "Should generate string");
    ASSERT(strlen(result) == 32, "String should have correct length");
    
    // All characters should be from alphabet
    for (int i = 0; i < 32; i++) {
        ASSERT(result[i] == 'a' || result[i] == 'b' || result[i] == 'c',
               "Character should be from alphabet");
    }
}

TEST(test_secure_random_alphanumeric) {
    char result[65];

    VjRandomError const err = vj_secure_random_alphanumeric(64, result);
    ASSERT(err == VJ_RANDOM_OK, "Should generate alphanumeric");
    ASSERT(strlen(result) == 64, "Should have correct length");
    
    // Check all characters are alphanumeric
    for (int i = 0; i < 64; i++) {
        char const c = result[i];
        bool const valid =
            (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        ASSERT(valid, "Character should be alphanumeric");
    }
}

TEST(test_secure_random_hex) {
    char result[33];

    VjRandomError const err = vj_secure_random_hex(32, result);
    ASSERT(err == VJ_RANDOM_OK, "Should generate hex");
    ASSERT(strlen(result) == 32, "Should have correct length");
    
    for (int i = 0; i < 32; i++) {
        char const c = result[i];
        bool const valid = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        ASSERT(valid, "Character should be hex");
    }
}

// ============================================================================
// UUID Tests
// ============================================================================

TEST(test_secure_random_uuid4) {
    char uuid[37];

    VjRandomError const err = vj_secure_random_uuid4(uuid);
    ASSERT(err == VJ_RANDOM_OK, "Should generate UUID");
    ASSERT(strlen(uuid) == 36, "UUID should be 36 chars");
    
    // Check format: 8-4-4-4-12
    ASSERT(uuid[8] == '-', "Should have dash at position 8");
    ASSERT(uuid[13] == '-', "Should have dash at position 13");
    ASSERT(uuid[18] == '-', "Should have dash at position 18");
    ASSERT(uuid[23] == '-', "Should have dash at position 23");
    
    // Check version (should be '4')
    ASSERT(uuid[14] == '4', "UUID version should be 4");
    
    // Check variant (should be '8', '9', 'a', or 'b')
    char const v = uuid[19];
    ASSERT(v == '8' || v == '9' || v == 'a' || v == 'b',
           "UUID variant should be RFC 4122");
}

TEST(test_secure_random_uuid4_uniqueness) {
    char uuid1[37];
    char uuid2[37];

    vj_secure_random_uuid4(uuid1);
    vj_secure_random_uuid4(uuid2);
    
    ASSERT(strcmp(uuid1, uuid2) != 0, "Two UUIDs should be different");
}

// ============================================================================
// Token Tests
// ============================================================================

TEST(test_secure_random_token) {
    char token[65];

    VjRandomError const err = vj_secure_random_token(32, token, sizeof(token));
    ASSERT(err == VJ_RANDOM_OK, "Should generate token");
    ASSERT(strlen(token) == 64, "32 bytes = 64 hex chars");
    
    // Check all chars are hex
    for (int i = 0; i < 64; i++) {
        char const c = token[i];
        bool const valid = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        ASSERT(valid, "Token char should be hex");
    }
}

TEST(test_secure_random_token_urlsafe) {
    char token[65];

    VjRandomError const err = vj_secure_random_token_urlsafe(32, token, sizeof(token));
    ASSERT(err == VJ_RANDOM_OK, "Should generate URL-safe token");
    
    // Check all chars are URL-safe base64
    for (size_t i = 0; i < strlen(token); i++) {
        char const c = token[i];
        bool const valid = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                           (c >= '0' && c <= '9') || c == '-' || c == '_';
        ASSERT(valid, "Token char should be URL-safe");
    }
}

// ============================================================================
// Shuffle Tests
// ============================================================================

TEST(test_secure_random_shuffle) {
    int array[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    int const original[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};

    VjRandomError const err = vj_secure_random_shuffle(array, 10, sizeof(int));
    ASSERT(err == VJ_RANDOM_OK, "Should shuffle");
    
    // Check all elements still present
    int sum = 0;
    for (int i = 0; i < 10; i++) {
        sum += array[i];
    }
    ASSERT(sum == 45, "Sum should be preserved after shuffle");
    
    // Check that array changed (statistically improbable to be same)
    int same = 0;
    for (int i = 0; i < 10; i++) {
        if (array[i] == original[i]) same++;
    }
    ASSERT(same < 10, "Array should be shuffled");
}

TEST(test_secure_random_choice) {
    const char* const options[] = {"apple", "banana", "cherry"};
    const char* result;
    
    int counts[3] = {};
    for (int i = 0; i < 300; i++) {
        VjRandomError const err = vj_secure_random_choice(
            reinterpret_cast<const void*>(options), 3, sizeof(const char*),
            reinterpret_cast<void*>(&result));
        ASSERT(err == VJ_RANDOM_OK, "Should choose");

        if (result == options[0]) {
            counts[0]++;
        } else if (result == options[1]) {
            counts[1]++;
        } else if (result == options[2]) {
            counts[2]++;
        }
    }
    
    // Each option should be chosen at least sometimes
    ASSERT(counts[0] > 50, "Should choose apple");
    ASSERT(counts[1] > 50, "Should choose banana");
    ASSERT(counts[2] > 50, "Should choose cherry");
}

// ============================================================================
// Error String Tests
// ============================================================================

TEST(test_secure_random_error_str) {
    ASSERT(strcmp(vj_secure_random_error_str(VJ_RANDOM_OK), "success") == 0,
           "OK should be 'success'");
    ASSERT(strcmp(vj_secure_random_error_str(VJ_RANDOM_ERROR_INVALID_RANGE), 
                  "invalid range") == 0, "Should return error string");
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("VJ Secure Random Tests\n");
    printf("======================\n\n");
    
    // Init tests
    RUN_TEST(test_secure_random_init);
    RUN_TEST(test_secure_random_available);
    RUN_TEST(test_secure_random_source_name);
    RUN_TEST(test_secure_random_create_destroy);
    
    // Bytes tests
    RUN_TEST(test_secure_random_bytes);
    RUN_TEST(test_secure_random_bytes_uniqueness);
    
    // Integer tests
    RUN_TEST(test_secure_random_u32);
    RUN_TEST(test_secure_random_u64);
    RUN_TEST(test_secure_random_u32_range);
    RUN_TEST(test_secure_random_u32_between);
    
    // Float tests
    RUN_TEST(test_secure_random_float);
    RUN_TEST(test_secure_random_double);
    RUN_TEST(test_secure_random_double_range);
    
    // Boolean tests
    RUN_TEST(test_secure_random_bool);
    RUN_TEST(test_secure_random_bool_probability);
    
    // String tests
    RUN_TEST(test_secure_random_string);
    RUN_TEST(test_secure_random_alphanumeric);
    RUN_TEST(test_secure_random_hex);
    
    // UUID tests
    RUN_TEST(test_secure_random_uuid4);
    RUN_TEST(test_secure_random_uuid4_uniqueness);
    
    // Token tests
    RUN_TEST(test_secure_random_token);
    RUN_TEST(test_secure_random_token_urlsafe);
    
    // Shuffle tests
    RUN_TEST(test_secure_random_shuffle);
    RUN_TEST(test_secure_random_choice);
    
    // Error tests
    RUN_TEST(test_secure_random_error_str);
    
    TEST_SUITE_END();
}
