/**
 * @file test.hpp
 * @brief C++ test helpers for VJ unit tests (Week 13)
 *
 * Includes the C macros from test.h for backward compatibility and adds
 * GoogleTest-style EXPECT_* aliases plus a minimal TestFixture base class.
 */

#ifndef VJ_TEST_HPP
#define VJ_TEST_HPP

#include "test.h"

#include <cstdio>
#include <cstring>

#define EXPECT(condition) ASSERT(condition, "EXPECT failed")
#define EXPECT_EQ(actual, expected) ASSERT_EQ(actual, expected, "EXPECT_EQ failed")
#define EXPECT_NE(actual, expected) ASSERT((actual) != (expected), "EXPECT_NE failed")
#define EXPECT_STR_EQ(actual, expected) ASSERT_STR_EQ(actual, expected, "EXPECT_STR_EQ failed")
#define EXPECT_TRUE(condition) ASSERT(condition, "EXPECT_TRUE failed")
#define EXPECT_FALSE(condition) ASSERT(!(condition), "EXPECT_FALSE failed")
#define EXPECT_MEM_EQ(actual, expected, len) \
    ASSERT_MEM_EQ(actual, expected, len, "EXPECT_MEM_EQ failed")

namespace vj::test {

/** Minimal fixture with virtual SetUp/TearDown hooks. */
struct TestFixture {
    virtual ~TestFixture() = default;

    virtual void SetUp() {}
    virtual void TearDown() {}
};

/** Runs SetUp after full derived construction and TearDown on scope exit. */
template <typename Fixture>
class FixtureRunner {
    Fixture fixture_;

   public:
    FixtureRunner() {
        fixture_.SetUp();
    }
    ~FixtureRunner() {
        fixture_.TearDown();
    }

    Fixture& get() {
        return fixture_;
    }
    const Fixture& get() const {
        return fixture_;
    }
    Fixture* operator->() {
        return &fixture_;
    }
    const Fixture* operator->() const {
        return &fixture_;
    }
};

extern template class FixtureRunner<TestFixture>;

}  // namespace vj::test

#endif /* VJ_TEST_HPP */
