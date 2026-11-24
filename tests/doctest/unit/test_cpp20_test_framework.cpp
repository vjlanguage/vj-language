// Smoke tests for the C++ doctest runner and fixture setup.

#include "doctest/doctest.h"

#include <cstring>

TEST_CASE("test_expect_eq_smoke") {
    REQUIRE(2 == 1 + 1);
}

TEST_CASE("test_expect_str_eq_smoke") {
    REQUIRE(std::strcmp("vj", "vj") == 0);
}

TEST_CASE("test_expect_ne_smoke") {
    REQUIRE(1 != 2);
}

TEST_CASE("test_expect_bool_smoke") {
    REQUIRE(true);
    REQUIRE(!(false));
}

namespace {

class CounterFixture {
public:
    CounterFixture() {
        value = 7;
    }
    ~CounterFixture() {
        value = 0;
    }
    int get_value() const { return value; }

private:
    int value = 0;
};

}  // namespace

TEST_CASE_FIXTURE(CounterFixture, "test_fixture_lifecycle") {
    REQUIRE(get_value() == 7);
}
