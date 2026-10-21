#pragma once

#include <cstdio>
#include <cstdlib>

namespace vj::engine::cpp::test {

inline void require(bool condition, const char* expression, const char* file, int line) {
    if (!condition) {
        std::fprintf(stderr, "%s:%d: requirement failed: %s\n", file, line, expression);
        std::abort();
    }
}

} // namespace vj::engine::cpp::test

// Test operations and checks must run even when the product defines NDEBUG.
#define VJ_TEST_REQUIRE(expression) \
    ::vj::engine::cpp::test::require(static_cast<bool>(expression), #expression, __FILE__, __LINE__)
