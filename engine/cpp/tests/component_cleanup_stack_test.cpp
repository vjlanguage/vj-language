#include "vj/component_cleanup_stack.hpp"

using vj::engine::cpp::ComponentCleanupStack;

int main() {
#define REQUIRE(condition) do { if (!(condition)) return 1; } while (false)
    ComponentCleanupStack stack;
    std::string error;
    REQUIRE(!stack.register_region({UINT32_MAX, 1, 2, true}, error));
    REQUIRE(stack.register_region({1, 10, 20, false}, error));
    // The same checked defer site may register once per loop iteration; the
    // stack identity is paired with LIFO depth, not treated as a global key.
    REQUIRE(stack.register_region({1, 10, 20, false}, error));
    REQUIRE(stack.register_region({2, 11, 21, true}, error));
    REQUIRE(stack.request_cancellation(error));
    auto current = stack.begin_unwind(error);
    REQUIRE(current && current->identity == 2 && current->registration == 2 && stack.cancellation_masked());
    REQUIRE(stack.active_region() && stack.active_region()->identity == 2);
    auto next = stack.begin_unwind(error);
    REQUIRE(next && next->identity == 2);
    REQUIRE(!stack.complete_region(1, 1, error));
    next = stack.complete_region(2, 2, error);
    REQUIRE(next && next->identity == 1 && next->registration == 1);
    REQUIRE(!stack.complete_region(1, 99, error));
    next = stack.complete_region(1, 1, error);
    REQUIRE(next && next->identity == 1 && next->registration == 0);
    // A completion callback from the previous activation must not settle the
    // newly active region, even when the checked defer-site identity repeats.
    REQUIRE(!stack.complete_region(1, 1, error));
    REQUIRE(stack.active_region() && stack.active_region()->identity == 1 &&
            stack.active_region()->registration == 0);
    next = stack.complete_region(1, 0, error);
    REQUIRE(!next && stack.state() == ComponentCleanupStack::State::Settled);
    REQUIRE(!stack.active_region());
    REQUIRE(!stack.cancellation_masked());
    REQUIRE(!stack.register_region({3, 12, 22, false}, error));
    REQUIRE(stack.request_cancellation(error));

    ComponentCleanupStack failed;
    REQUIRE(failed.register_region({3, 12, 22, true}, error));
    REQUIRE(failed.request_cancellation(error));
    REQUIRE(failed.begin_unwind(error));
    REQUIRE(failed.fail(error));
    REQUIRE(failed.state() == ComponentCleanupStack::State::Failed);
    REQUIRE(!failed.cancellation_masked());
    REQUIRE(!failed.request_cancellation(error));
    REQUIRE(!failed.begin_unwind(error));
    ComponentCleanupStack empty;
    REQUIRE(empty.request_cancellation(error));
    REQUIRE(!empty.begin_unwind(error) && empty.state() == ComponentCleanupStack::State::Settled);
    return 0;
}
