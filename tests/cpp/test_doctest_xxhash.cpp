/**
 * @file test_doctest_xxhash.cpp
 * @brief doctest port of tests/unit/test_xxhash.c  (T-10.5)
 *
 * Verifies XXH64 stability using doctest v2.4.11 (vendored header-only).
 * Build: zig build test-doctest -Ddoctest=true
 */

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstring>
#include <cstdint>
#include <cstdio>

extern "C" {
#include "vj_xxhash.hpp"
}

TEST_SUITE("xxhash") {
    TEST_CASE("same input yields same hash on repeated calls") {
        const char* path = "/home/user/project/src/main.vj";
        auto h1 = static_cast<uint64_t>(XXH64(path, std::strlen(path), 0));
        auto h2 = static_cast<uint64_t>(XXH64(path, std::strlen(path), 0));
        CHECK(h1 == h2);
    }

    TEST_CASE("different inputs produce different hashes") {
        const char* a = "/project/src/foo.vj";
        const char* b = "/project/src/bar.vj";
        auto ha = static_cast<uint64_t>(XXH64(a, std::strlen(a), 0));
        auto hb = static_cast<uint64_t>(XXH64(b, std::strlen(b), 0));
        CHECK(ha != hb);
    }

    TEST_CASE("empty string hash is stable") {
        auto h1 = static_cast<uint64_t>(XXH64("", 0, 0));
        auto h2 = static_cast<uint64_t>(XXH64("", 0, 0));
        CHECK(h1 == h2);
    }

    TEST_CASE("binary data hash is stable") {
        uint64_t data[2] = {0xDEADBEEFCAFEBABEULL, 42U};
        auto h1 = static_cast<uint64_t>(XXH64(data, sizeof(data), 0));
        auto h2 = static_cast<uint64_t>(XXH64(data, sizeof(data), 0));
        CHECK(h1 == h2);
    }

    TEST_CASE("hex key is exactly 16 chars and stable") {
        const char* path = "/project/stdlib/std/string.vj";
        char key1[17];
        char key2[17];
        std::snprintf(key1, sizeof(key1), "%016llx",
                      static_cast<unsigned long long>(XXH64(path, std::strlen(path), 0)));
        std::snprintf(key2, sizeof(key2), "%016llx",
                      static_cast<unsigned long long>(XXH64(path, std::strlen(path), 0)));
        CHECK(std::strcmp(key1, key2) == 0);
        CHECK(std::strlen(key1) == 16U);
    }

}  // TEST_SUITE("xxhash")
