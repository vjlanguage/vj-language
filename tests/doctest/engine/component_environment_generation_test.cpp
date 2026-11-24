#include "vj/component_environment_generation.hpp"
#include "vj/component_process_environment.hpp"
#include "doctest/doctest.h"

#include <cstdint>
#include <limits>

TEST_CASE("component_environment_generation_matches_signed_runtime_contract") {
    vj::engine::cpp::ComponentEnvironmentGeneration generation;
    CHECK(generation.value() == 0);

    generation.advance();
    CHECK(generation.value() == 1);

    CHECK(vj::engine::cpp::ComponentEnvironmentGeneration::next(
        std::numeric_limits<std::int64_t>::max() - 1) == std::numeric_limits<std::int64_t>::max());
    CHECK(vj::engine::cpp::ComponentEnvironmentGeneration::next(
        std::numeric_limits<std::int64_t>::max()) == std::numeric_limits<std::int64_t>::max());
}
