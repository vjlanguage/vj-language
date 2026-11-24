/**
 * VJ Secure Random Tests
 */

#include <cstdio>
#include <cstdint>
#include "doctest/doctest.h"
#include "vj/secure_random.hpp"
#include "vj/secure_random_view.hpp"

#include <cstring>

// ============================================================================
// Initialization Tests
// ============================================================================

TEST_CASE("test_secure_random_init") {
    VjRandomError err = vj_secure_random_init();
    REQUIRE(err == VJ_RANDOM_OK);
    
    // Double init should be safe
    err = vj_secure_random_init();
    REQUIRE(err == VJ_RANDOM_OK);
}

TEST_CASE("test_secure_random_available") {
    bool const available = vj_secure_random_is_available();
    REQUIRE(available == true);
}

TEST_CASE("test_secure_random_source_name") {
    const char* name = vj_secure_random_source_name();
    REQUIRE(name != nullptr);
    REQUIRE(strlen(name) > 0);
    printf("  Random source: %s\n", name);
}

TEST_CASE("test_secure_random_create_destroy") {
    vj::SecureRandomGuard rng;
    REQUIRE(rng);
    REQUIRE(rng.view());
}

// ============================================================================
// Bytes Generation Tests
// ============================================================================

TEST_CASE("test_secure_random_bytes") {
    uint8_t buffer[64] = {};

    VjRandomError const err = vj_secure_random_bytes(buffer, 64);
    REQUIRE(err == VJ_RANDOM_OK);
    
    // Check that buffer is not all zeros (statistically improbable)
    int nonzero = 0;
    for (int i = 0; i < 64; i++) {
        if (buffer[i] != 0) nonzero++;
    }
    REQUIRE(nonzero > 0);
}

TEST_CASE("test_secure_random_bytes_uniqueness") {
    uint8_t buffer1[32];
    uint8_t buffer2[32];

    vj_secure_random_bytes(buffer1, 32);
    vj_secure_random_bytes(buffer2, 32);
    
    // Two random 32-byte buffers should be different
    REQUIRE(memcmp(buffer1, buffer2, 32) != 0);
}

// ============================================================================
// Integer Generation Tests
// ============================================================================

TEST_CASE("test_secure_random_u32") {
    uint32_t values[100];
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_u32(&values[i]);
        REQUIRE(err == VJ_RANDOM_OK);
    }
    
    // Check for some variety
    int unique = 1;
    for (int i = 1; i < 100; i++) {
        if (values[i] != values[0]) unique++;
    }
    REQUIRE(unique > 10);
}

TEST_CASE("test_secure_random_u64") {
    uint64_t values[100];
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_u64(&values[i]);
        REQUIRE(err == VJ_RANDOM_OK);
    }
    
    int unique = 1;
    for (int i = 1; i < 100; i++) {
        if (values[i] != values[0]) unique++;
    }
    REQUIRE(unique > 10);
}

TEST_CASE("test_secure_random_u32_range") {
    uint32_t value;
    
    // Test with max = 10
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_u32_range(10, &value);
        REQUIRE(err == VJ_RANDOM_OK);
        REQUIRE(value < 10);
    }
    
    // Test with max = 1 (should always return 0)
    for (int i = 0; i < 10; i++) {
        VjRandomError const err = vj_secure_random_u32_range(1, &value);
        REQUIRE(err == VJ_RANDOM_OK);
        REQUIRE(value == 0);
    }
    
    // Test with max = 0 (should error)
    VjRandomError const err = vj_secure_random_u32_range(0, &value);
    REQUIRE(err == VJ_RANDOM_ERROR_INVALID_RANGE);
}

TEST_CASE("test_secure_random_u32_between") {
    uint32_t value;
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_u32_between(10, 20, &value);
        REQUIRE(err == VJ_RANDOM_OK);
        REQUIRE(static_cast<bool>(value >= 10 && value <= 20));
    }
    
    // Test same min and max
    VjRandomError const err = vj_secure_random_u32_between(42, 42, &value);
    REQUIRE(err == VJ_RANDOM_OK);
    REQUIRE(value == 42);
}

// ============================================================================
// Floating Point Generation Tests
// ============================================================================

TEST_CASE("test_secure_random_float") {
    float value;
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_float(&value);
        REQUIRE(err == VJ_RANDOM_OK);
        REQUIRE(static_cast<bool>(value >= 0.0F && value < 1.0F));
    }
}

TEST_CASE("test_secure_random_double") {
    double value;
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_double(&value);
        REQUIRE(err == VJ_RANDOM_OK);
        REQUIRE(static_cast<bool>(value >= 0.0 && value < 1.0));
    }
}

TEST_CASE("test_secure_random_double_range") {
    double value;
    
    for (int i = 0; i < 100; i++) {
        VjRandomError const err = vj_secure_random_double_range(-10.0, 10.0, &value);
        REQUIRE(err == VJ_RANDOM_OK);
        REQUIRE(static_cast<bool>(value >= -10.0 && value < 10.0));
    }
}

// ============================================================================
// Boolean Generation Tests
// ============================================================================

TEST_CASE("test_secure_random_bool") {
    int true_count = 0;
    int false_count = 0;
    
    for (int i = 0; i < 1000; i++) {
        bool value;
        VjRandomError const err = vj_secure_random_bool(&value);
        REQUIRE(err == VJ_RANDOM_OK);
        if (value) {
            true_count++;
        } else {
            false_count++;
        }
    }
    
    // Should have rough 50/50 distribution
    REQUIRE(true_count > 300);
    REQUIRE(false_count > 300);
}

TEST_CASE("test_secure_random_bool_probability") {
    bool value;
    
    // Probability 0 should always return false
    for (int i = 0; i < 10; i++) {
        vj_secure_random_bool_probability(0.0, &value);
        REQUIRE(value == false);
    }
    
    // Probability 1 should always return true
    for (int i = 0; i < 10; i++) {
        vj_secure_random_bool_probability(1.0, &value);
        REQUIRE(value == true);
    }
}

// ============================================================================
// String Generation Tests
// ============================================================================

TEST_CASE("test_secure_random_string") {
    char result[33];

    VjRandomError const err = vj_secure_random_string("abc", 32, result);
    REQUIRE(err == VJ_RANDOM_OK);
    REQUIRE(strlen(result) == 32);
    
    // All characters should be from alphabet
    for (int i = 0; i < 32; i++) {
        REQUIRE(static_cast<bool>(result[i] == 'a' || result[i] == 'b' || result[i] == 'c'));
    }
}

TEST_CASE("test_secure_random_alphanumeric") {
    char result[65];

    VjRandomError const err = vj_secure_random_alphanumeric(64, result);
    REQUIRE(err == VJ_RANDOM_OK);
    REQUIRE(strlen(result) == 64);
    
    // Check all characters are alphanumeric
    for (int i = 0; i < 64; i++) {
        char const c = result[i];
        bool const valid =
            (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        REQUIRE(valid);
    }
}

TEST_CASE("test_secure_random_hex") {
    char result[33];

    VjRandomError const err = vj_secure_random_hex(32, result);
    REQUIRE(err == VJ_RANDOM_OK);
    REQUIRE(strlen(result) == 32);
    
    for (int i = 0; i < 32; i++) {
        char const c = result[i];
        bool const valid = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        REQUIRE(valid);
    }
}

// ============================================================================
// UUID Tests
// ============================================================================

TEST_CASE("test_secure_random_uuid4") {
    char uuid[37];

    VjRandomError const err = vj_secure_random_uuid4(uuid);
    REQUIRE(err == VJ_RANDOM_OK);
    REQUIRE(strlen(uuid) == 36);
    
    // Check format: 8-4-4-4-12
    REQUIRE(uuid[8] == '-');
    REQUIRE(uuid[13] == '-');
    REQUIRE(uuid[18] == '-');
    REQUIRE(uuid[23] == '-');
    
    // Check version (should be '4')
    REQUIRE(uuid[14] == '4');
    
    // Check variant (should be '8', '9', 'a', or 'b')
    char const v = uuid[19];
    REQUIRE(static_cast<bool>(v == '8' || v == '9' || v == 'a' || v == 'b'));
}

TEST_CASE("test_secure_random_uuid4_uniqueness") {
    char uuid1[37];
    char uuid2[37];

    vj_secure_random_uuid4(uuid1);
    vj_secure_random_uuid4(uuid2);
    
    REQUIRE(strcmp(uuid1, uuid2) != 0);
}

// ============================================================================
// Token Tests
// ============================================================================

TEST_CASE("test_secure_random_token") {
    char token[65];

    VjRandomError const err = vj_secure_random_token(32, token, sizeof(token));
    REQUIRE(err == VJ_RANDOM_OK);
    REQUIRE(strlen(token) == 64);
    
    // Check all chars are hex
    for (int i = 0; i < 64; i++) {
        char const c = token[i];
        bool const valid = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        REQUIRE(valid);
    }
}

TEST_CASE("test_secure_random_token_urlsafe") {
    char token[65];

    VjRandomError const err = vj_secure_random_token_urlsafe(32, token, sizeof(token));
    REQUIRE(err == VJ_RANDOM_OK);
    
    // Check all chars are URL-safe base64
    for (size_t i = 0; i < strlen(token); i++) {
        char const c = token[i];
        bool const valid = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                           (c >= '0' && c <= '9') || c == '-' || c == '_';
        REQUIRE(valid);
    }
}

// ============================================================================
// Shuffle Tests
// ============================================================================

TEST_CASE("test_secure_random_shuffle") {
    int array[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    int const original[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};

    VjRandomError const err = vj_secure_random_shuffle(array, 10, sizeof(int));
    REQUIRE(err == VJ_RANDOM_OK);
    
    // Check all elements still present
    int sum = 0;
    for (int i = 0; i < 10; i++) {
        sum += array[i];
    }
    REQUIRE(sum == 45);
    
    // Check that array changed (statistically improbable to be same)
    int same = 0;
    for (int i = 0; i < 10; i++) {
        if (array[i] == original[i]) same++;
    }
    REQUIRE(same < 10);
}

TEST_CASE("test_secure_random_choice") {
    const char* const options[] = {"apple", "banana", "cherry"};
    const char* result;
    
    int counts[3] = {};
    for (int i = 0; i < 300; i++) {
        VjRandomError const err = vj_secure_random_choice(
            reinterpret_cast<const void*>(options), 3, sizeof(const char*),
            reinterpret_cast<void*>(&result));
        REQUIRE(err == VJ_RANDOM_OK);

        if (result == options[0]) {
            counts[0]++;
        } else if (result == options[1]) {
            counts[1]++;
        } else if (result == options[2]) {
            counts[2]++;
        }
    }
    
    // Each option should be chosen at least sometimes
    REQUIRE(counts[0] > 50);
    REQUIRE(counts[1] > 50);
    REQUIRE(counts[2] > 50);
}

// ============================================================================
// Error String Tests
// ============================================================================

TEST_CASE("test_secure_random_error_str") {
    REQUIRE(strcmp(vj_secure_random_error_str(VJ_RANDOM_OK), "success") == 0);
    REQUIRE(strcmp(vj_secure_random_error_str(VJ_RANDOM_ERROR_INVALID_RANGE), 
                  "invalid range") == 0);
}

// ============================================================================
