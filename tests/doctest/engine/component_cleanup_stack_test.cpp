#include "doctest/doctest.h"

#include "vj/component_cleanup_stack.hpp"

using vj::engine::cpp::ComponentCleanupStack;

TEST_CASE("component cleanup stack unwinds registrations in reverse order") {
    ComponentCleanupStack stack;
    std::string error;
    CHECK_FALSE(stack.register_region({UINT32_MAX, 1, 2, true}, error));
    REQUIRE(stack.register_region({1, 10, 20, false}, error));
    // The same checked defer site may register once per loop iteration; the
    // stack identity is paired with LIFO depth, not treated as a global key.
    REQUIRE(stack.register_region({1, 10, 20, false}, error));
    REQUIRE(stack.register_region({2, 11, 21, true}, error));
    REQUIRE(stack.request_cancellation(error));
    auto current = stack.begin_unwind(error);
    REQUIRE(current);
    CHECK(current->identity == 2);
    CHECK(current->registration == 2);
    CHECK(stack.cancellation_masked());
    REQUIRE(stack.active_region());
    CHECK(stack.active_region()->identity == 2);
    auto next = stack.begin_unwind(error);
    REQUIRE(next);
    CHECK(next->identity == 2);
    CHECK_FALSE(stack.complete_region(1, 1, error));
    next = stack.complete_region(2, 2, error);
    REQUIRE(next);
    CHECK(next->identity == 1);
    CHECK(next->registration == 1);
    CHECK_FALSE(stack.complete_region(1, 99, error));
    next = stack.complete_region(1, 1, error);
    REQUIRE(next);
    CHECK(next->identity == 1);
    CHECK(next->registration == 0);
    // A completion callback from the previous activation must not settle the
    // newly active region, even when the checked defer-site identity repeats.
    CHECK_FALSE(stack.complete_region(1, 1, error));
    REQUIRE(stack.active_region());
    CHECK(stack.active_region()->identity == 1);
    CHECK(stack.active_region()->registration == 0);
    next = stack.complete_region(1, 0, error);
    CHECK_FALSE(next);
    CHECK(stack.state() == ComponentCleanupStack::State::Settled);
    CHECK_FALSE(stack.active_region());
    CHECK_FALSE(stack.cancellation_masked());
    CHECK_FALSE(stack.register_region({3, 12, 22, false}, error));
    CHECK(stack.request_cancellation(error));

    ComponentCleanupStack failed;
    REQUIRE(failed.register_region({3, 12, 22, true}, error));
    REQUIRE(failed.request_cancellation(error));
    REQUIRE(failed.begin_unwind(error));
    CHECK(failed.fail(error));
    CHECK(failed.state() == ComponentCleanupStack::State::Failed);
    CHECK_FALSE(failed.cancellation_masked());
    CHECK_FALSE(failed.request_cancellation(error));
    CHECK_FALSE(failed.begin_unwind(error));

    ComponentCleanupStack empty;
    CHECK(empty.request_cancellation(error));
    CHECK_FALSE(empty.begin_unwind(error));
    CHECK(empty.state() == ComponentCleanupStack::State::Settled);
}
