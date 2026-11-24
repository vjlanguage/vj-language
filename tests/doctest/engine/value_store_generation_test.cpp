#include "value_store_generation.hpp"
#include "doctest/doctest.h"

#include <cstdint>
#include <limits>

TEST_CASE("value_store_generation_retires_at_exhaustion") {
    std::uint32_t generation = 1;
    bool retired = false;

    CHECK(vj::engine::cpp::detail::advance_value_store_generation(generation, retired));
    CHECK(generation == 2);
    CHECK_FALSE(retired);

    generation = std::numeric_limits<std::uint32_t>::max() - 1;
    CHECK(vj::engine::cpp::detail::advance_value_store_generation(generation, retired));
    CHECK(generation == std::numeric_limits<std::uint32_t>::max());
    CHECK_FALSE(retired);

    CHECK_FALSE(vj::engine::cpp::detail::advance_value_store_generation(generation, retired));
    CHECK(generation == std::numeric_limits<std::uint32_t>::max());
    CHECK(retired);
}
