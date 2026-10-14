/**
 * @file test_fixture_inst.cpp
 * @brief Explicit template instantiation for test.hpp FixtureRunner (Week 16 Day 79).
 *
 * Keeps FixtureRunner template body out of repeated header instantiations when
 * many C++ test TUs include test.hpp with the same fixture types.
 */

#include "test.hpp"

namespace vj::test {

template class FixtureRunner<TestFixture>;

}  // namespace vj::test
