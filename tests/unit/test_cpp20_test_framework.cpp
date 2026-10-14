/**
 * @file test_cpp20_test_framework.cpp
 * @brief Week 13 smoke tests for tests/test.hpp EXPECT_* macros.
 *
 *   zig build test-cpp20-test-framework
 */

#include "test.h"
#include "test.hpp"

TEST(test_expect_eq_smoke) {
    EXPECT_EQ(2, 1 + 1);
}

TEST(test_expect_str_eq_smoke) {
    EXPECT_STR_EQ("vj", "vj");
}

TEST(test_expect_ne_smoke) {
    EXPECT_NE(1, 2);
}

TEST(test_expect_bool_smoke) {
    EXPECT_TRUE(true);
    EXPECT_FALSE(false);
}

namespace {

class CounterFixture : public vj::test::TestFixture {
public:
    void SetUp() override {
        value = 7;
    }
    void TearDown() override {
        value = 0;
    }
    int get_value() const { return value; }

private:
    int value = 0;
};

}  // namespace

TEST(test_fixture_lifecycle) {
    vj::test::FixtureRunner<CounterFixture> fx;
    EXPECT_EQ(fx->get_value(), 7);
}

int main() {
    TEST_SUITE_BEGIN("C++ Test Framework (test.hpp)");
    RUN_TEST(test_expect_eq_smoke);
    RUN_TEST(test_expect_str_eq_smoke);
    RUN_TEST(test_expect_ne_smoke);
    RUN_TEST(test_expect_bool_smoke);
    RUN_TEST(test_fixture_lifecycle);
    TEST_SUITE_END();
}
