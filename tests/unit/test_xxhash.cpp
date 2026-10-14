/**
 * @file test_xxhash.cpp
 * @brief Unit tests for xxHash integration (T-4.5), Week 13 test.hpp pilot.
 *
 * Build: zig build test-xxhash -Dxxhash=true
 * Rollback: -Duse_cpp_xxhash_test=false
 */

#include "test.h"
#include "test.hpp"

extern "C" {
#include "vj_xxhash.hpp"
}

#include <cstdint>
#include <cstdio>
#include <cstring>

TEST(test_same_input_same_hash) {
    const char* path = "/home/user/project/src/main.vj";
    const uint64_t h1 = static_cast<uint64_t>(XXH64(path, std::strlen(path), 0));
    const uint64_t h2 = static_cast<uint64_t>(XXH64(path, std::strlen(path), 0));
    EXPECT_EQ(h1, h2);
}

TEST(test_different_inputs_different_hashes) {
    const char* a = "/project/src/foo.vj";
    const char* b = "/project/src/bar.vj";
    const uint64_t ha = static_cast<uint64_t>(XXH64(a, std::strlen(a), 0));
    const uint64_t hb = static_cast<uint64_t>(XXH64(b, std::strlen(b), 0));
    EXPECT_NE(ha, hb);
}

TEST(test_empty_string_stable) {
    const uint64_t h1 = static_cast<uint64_t>(XXH64("", 0, 0));
    const uint64_t h2 = static_cast<uint64_t>(XXH64("", 0, 0));
    EXPECT_EQ(h1, h2);
}

TEST(test_binary_data_stable) {
    const uint64_t data[2] = {0xDEADBEEFCAFEBABEULL, 42U};
    const uint64_t h1 = static_cast<uint64_t>(XXH64(data, sizeof(data), 0));
    const uint64_t h2 = static_cast<uint64_t>(XXH64(data, sizeof(data), 0));
    EXPECT_EQ(h1, h2);
}

TEST(test_hex_key_format) {
    const char* path = "/project/stdlib/std/string.vj";
    char key1[17]{};
    char key2[17]{};
    std::snprintf(key1, sizeof(key1), "%016llx",
                  static_cast<unsigned long long>(XXH64(path, std::strlen(path), 0)));
    std::snprintf(key2, sizeof(key2), "%016llx",
                  static_cast<unsigned long long>(XXH64(path, std::strlen(path), 0)));
    EXPECT_STR_EQ(key1, key2);
    EXPECT_EQ(std::strlen(key1), 16U);
}

int main() {
    TEST_SUITE_BEGIN("xxHash (test.hpp)");
    RUN_TEST(test_same_input_same_hash);
    RUN_TEST(test_different_inputs_different_hashes);
    RUN_TEST(test_empty_string_stable);
    RUN_TEST(test_binary_data_stable);
    RUN_TEST(test_hex_key_format);
    if (test_stats.failed == 0) {
        std::printf("XXHASH_UNIT_OK\n");
    }
    TEST_SUITE_END();
}
